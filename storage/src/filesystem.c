#include "storage.h"
#include <errno.h>
#include <sys/stat.h>

#define MAGIC_FILESYSTEM "FAT32_TRAIN"
#define FAT_LIBRE UINT32_C(0)
#define FAT_FIN UINT32_C(0x0FFFFFFF)
#define FAT_RESERVADO UINT32_C(0x0FFFFFFE)
#define TAM_NOMBRE_CHECKPOINT 23
#define TAM_ENTRADA_DIRECTORIO 32

typedef struct
{
	uint8_t ocupado;
	char nombre[TAM_NOMBRE_CHECKPOINT];
	uint32_t tamanio;
	uint32_t primer_bloque;
} __attribute__((packed)) t_entrada_directorio;

typedef struct
{
	char magic[11];
	uint32_t tamanio_bloque;
	uint32_t cantidad_bloques;
	uint32_t bloques_directorio;
} __attribute__((packed)) t_superbloque;

_Static_assert(sizeof(t_entrada_directorio) == TAM_ENTRADA_DIRECTORIO, "invalid directory entry size");
_Static_assert(sizeof(t_superbloque) == 23, "invalid superblock header size");

static FILE *volumen;
static char *path_volumen;
static uint32_t *fat;
static t_entrada_directorio *directorio;
static uint32_t bloques_fat;
static uint32_t primer_bloque_datos;
static uint32_t cantidad_entradas;
static pthread_mutex_t mutex_filesystem = PTHREAD_MUTEX_INITIALIZER;

static bool crear_directorio(const char *path)
{
	char *copia = strdup(path);
	if (copia == NULL)
		return false;
	for (char *p = copia + 1; *p; p++)
		if (*p == '/' || *p == '\\')
		{
			char separador = *p;
			*p = '\0';
			mkdir(copia, 0777);
			*p = separador;
		}
	bool ok = mkdir(copia, 0777) == 0 || errno == EEXIST;
	free(copia);
	return ok;
}

static long offset_bloque(uint32_t bloque)
{
	return (long)bloque * tam_bloque;
}

static long offset_fat(uint32_t entrada)
{
	return (long)tam_bloque + (long)entrada * sizeof(uint32_t);
}

static long offset_directorio(uint32_t entrada)
{
	return (long)(1 + bloques_fat) * tam_bloque + (long)entrada * TAM_ENTRADA_DIRECTORIO;
}

static bool escribir_fat(uint32_t entrada)
{
	if (fseek(volumen, offset_fat(entrada), SEEK_SET) != 0 ||
		fwrite(&fat[entrada], sizeof(uint32_t), 1, volumen) != 1)
		return false;
	return true;
}

static bool escribir_entrada(uint32_t indice)
{
	if (fseek(volumen, offset_directorio(indice), SEEK_SET) != 0 ||
		fwrite(&directorio[indice], sizeof(t_entrada_directorio), 1, volumen) != 1)
		return false;
	return true;
}

static int buscar_entrada(const char *nombre)
{
	for (uint32_t i = 0; i < cantidad_entradas; i++)
		if (directorio[i].ocupado && strcmp(directorio[i].nombre, nombre) == 0)
			return (int)i;
	return -1;
}

static int entrada_libre(void)
{
	for (uint32_t i = 0; i < cantidad_entradas; i++)
		if (!directorio[i].ocupado)
			return (int)i;
	return -1;
}

static void retardar_acceso(void)
{
	if (retardo_acceso_bloque > 0)
		usleep((useconds_t)retardo_acceso_bloque * 1000);
}

static void liberar_cadena(uint32_t primero)
{
	uint32_t actual = primero;
	while (actual < cant_bloques && actual >= primer_bloque_datos && fat[actual] != FAT_LIBRE)
	{
		uint32_t siguiente = fat[actual];
		fat[actual] = FAT_LIBRE;
		escribir_fat(actual);
		retardar_acceso();
		if (siguiente == FAT_FIN || siguiente == FAT_RESERVADO || siguiente == actual)
			break;
		actual = siguiente;
	}
}

static bool guardar_archivo(const char *nombre, const uint8_t *datos, uint32_t tamanio)
{
	if (strlen(nombre) >= TAM_NOMBRE_CHECKPOINT || nombre[0] == '\0')
		return false;
	int indice = buscar_entrada(nombre);
	bool entrada_nueva = indice < 0;
	if (entrada_nueva)
		indice = entrada_libre();
	if (indice < 0)
	{
		log_error(logger_storage, "## ERROR - Directorio lleno al intentar guardar: %s", nombre);
		return false;
	}

	uint32_t bloques_necesarios = (tamanio + (uint32_t)tam_bloque - 1) / (uint32_t)tam_bloque;
	uint32_t *bloques = bloques_necesarios == 0 ? NULL : malloc((size_t)bloques_necesarios * sizeof(uint32_t));
	uint32_t *bloques_anteriores = NULL;
	uint32_t cantidad_anteriores = 0;
	if (bloques_necesarios != 0 && bloques == NULL)
		return false;

	uint32_t disponibles = 0;
	for (uint32_t i = primer_bloque_datos; i < cant_bloques && disponibles < bloques_necesarios; i++)
		if (fat[i] == FAT_LIBRE)
			bloques[disponibles++] = i;
	if (!entrada_nueva && directorio[indice].primer_bloque != FAT_FIN)
	{
		bloques_anteriores = malloc((size_t)cant_bloques * sizeof(uint32_t));
		if (bloques_anteriores == NULL)
		{
			free(bloques);
			return false;
		}
		uint32_t actual = directorio[indice].primer_bloque;
		while (actual >= primer_bloque_datos && actual < (uint32_t)cant_bloques &&
			   cantidad_anteriores < (uint32_t)cant_bloques)
		{
			bloques_anteriores[cantidad_anteriores++] = actual;
			uint32_t siguiente = fat[actual];
			if (siguiente == FAT_FIN)
				break;
			actual = siguiente;
		}
		for (uint32_t i = 0; i < cantidad_anteriores && disponibles < bloques_necesarios; i++)
			bloques[disponibles++] = bloques_anteriores[i];
	}
	if (disponibles != bloques_necesarios)
	{
		free(bloques); free(bloques_anteriores);
		log_error(logger_storage, "## ERROR - Falta de espacio en FAT al intentar guardar: %s", nombre);
		return false;
	}

	if (!entrada_nueva)
		liberar_cadena(directorio[indice].primer_bloque);
	free(bloques_anteriores);
	for (uint32_t i = 0; i < bloques_necesarios; i++)
	{
		fat[bloques[i]] = i + 1 == bloques_necesarios ? FAT_FIN : bloques[i + 1];
		if (!escribir_fat(bloques[i]))
		{
			free(bloques);
			return false;
		}
		retardar_acceso();
		uint8_t *bloque = calloc(1, (size_t)tam_bloque);
		if (bloque == NULL)
		{
			free(bloques);
			return false;
		}
		size_t inicio = (size_t)i * (size_t)tam_bloque;
		size_t longitud = tamanio > inicio ? tamanio - inicio : 0;
		if (longitud > (size_t)tam_bloque) longitud = (size_t)tam_bloque;
		if (longitud != 0) memcpy(bloque, datos + inicio, longitud);
		bool ok = fseek(volumen, offset_bloque(bloques[i]), SEEK_SET) == 0 &&
				  fwrite(bloque, 1, (size_t)tam_bloque, volumen) == (size_t)tam_bloque;
		free(bloque);
		if (!ok)
		{
			free(bloques);
			return false;
		}
	}

	t_entrada_directorio *entrada = &directorio[indice];
	memset(entrada, 0, sizeof(*entrada));
	entrada->ocupado = 1;
	memcpy(entrada->nombre, nombre, strlen(nombre));
	entrada->tamanio = tamanio;
	entrada->primer_bloque = bloques_necesarios == 0 ? FAT_FIN : bloques[0];
	bool ok = escribir_entrada((uint32_t)indice) && fflush(volumen) == 0;
	free(bloques);
	return ok;
}

static bool cargar_archivo(const char *nombre, uint8_t **datos, uint32_t *tamanio)
{
	int indice = buscar_entrada(nombre);
	if (indice < 0)
		return false;
	t_entrada_directorio entrada = directorio[indice];
	uint8_t *contenido = malloc(entrada.tamanio == 0 ? 1 : entrada.tamanio);
	if (contenido == NULL)
		return false;
	uint32_t restante = entrada.tamanio;
	uint32_t actual = entrada.primer_bloque;
	uint32_t offset = 0;
	while (restante > 0)
	{
		if (actual < primer_bloque_datos || actual >= cant_bloques)
		{
			free(contenido);
			return false;
		}
		retardar_acceso();
		if (fseek(volumen, offset_bloque(actual), SEEK_SET) != 0)
		{
			free(contenido);
			return false;
		}
		uint32_t longitud = restante < (uint32_t)tam_bloque ? restante : (uint32_t)tam_bloque;
		if (fread(contenido + offset, 1, longitud, volumen) != longitud)
		{
			free(contenido);
			return false;
		}
		offset += longitud;
		restante -= longitud;
		uint32_t siguiente = fat[actual];
		retardar_acceso();
		if (restante > 0 && (siguiente == FAT_FIN || siguiente >= cant_bloques))
		{
			free(contenido);
			return false;
		}
		actual = siguiente;
	}
	*datos = contenido;
	*tamanio = entrada.tamanio;
	return true;
}

static bool eliminar_archivo(const char *nombre)
{
	int indice = buscar_entrada(nombre);
	if (indice < 0)
		return false;
	liberar_cadena(directorio[indice].primer_bloque);
	memset(&directorio[indice], 0, sizeof(t_entrada_directorio));
	return escribir_entrada((uint32_t)indice) && fflush(volumen) == 0;
}

bool inicializar_filesystem(void)
{
	if (tam_bloque < 32 || cant_bloques <= 0 || bloques_directorio <= 0 ||
		tam_bloque % sizeof(uint32_t) != 0)
		return false;
	if (!crear_directorio(path_storage))
		return false;
	size_t largo_path = strlen(path_storage) + sizeof("filesystem.dat");
	path_volumen = malloc(largo_path);
	if (path_volumen == NULL)
		return false;
	snprintf(path_volumen, largo_path, "%s%sfilesystem.dat", path_storage,
			 path_storage[strlen(path_storage) - 1] == '/' || path_storage[strlen(path_storage) - 1] == '\\' ? "" : "/");

	volumen = fopen(path_volumen, "r+b");
	bool nuevo = volumen == NULL;
	if (nuevo)
		volumen = fopen(path_volumen, "w+b");
	if (volumen == NULL)
		return false;

	bloques_fat = ((uint32_t)cant_bloques * sizeof(uint32_t) + (uint32_t)tam_bloque - 1) / (uint32_t)tam_bloque;
	primer_bloque_datos = 1 + bloques_fat + (uint32_t)bloques_directorio;
	if (primer_bloque_datos >= (uint32_t)cant_bloques)
		return false;
	cantidad_entradas = (uint32_t)bloques_directorio * (uint32_t)tam_bloque / TAM_ENTRADA_DIRECTORIO;
	fat = calloc((size_t)cant_bloques, sizeof(uint32_t));
	directorio = calloc(cantidad_entradas, sizeof(t_entrada_directorio));
	if (fat == NULL || directorio == NULL)
		return false;

	if (nuevo)
	{
		t_superbloque superbloque = {0};
		memcpy(superbloque.magic, MAGIC_FILESYSTEM, sizeof(superbloque.magic));
		superbloque.tamanio_bloque = (uint32_t)tam_bloque;
		superbloque.cantidad_bloques = (uint32_t)cant_bloques;
		superbloque.bloques_directorio = (uint32_t)bloques_directorio;
		uint8_t *bloque_cero = calloc(1, (size_t)tam_bloque);
		if (bloque_cero == NULL)
			return false;
		memcpy(bloque_cero, &superbloque, sizeof(superbloque));
		bool ok = fwrite(bloque_cero, 1, (size_t)tam_bloque, volumen) == (size_t)tam_bloque;
		free(bloque_cero);
		if (!ok)
			return false;
		for (uint32_t i = 0; i < primer_bloque_datos; i++)
			fat[i] = FAT_RESERVADO;
		for (uint32_t i = 0; i < (uint32_t)cant_bloques; i++)
			if (!escribir_fat(i))
				return false;
		uint8_t *cero = calloc(1, (size_t)tam_bloque);
		if (cero == NULL)
			return false;
		for (uint32_t b = 0; b < (uint32_t)bloques_directorio; b++)
		{
			if (fseek(volumen, offset_bloque(1 + bloques_fat + b), SEEK_SET) != 0 ||
				fwrite(cero, 1, (size_t)tam_bloque, volumen) != (size_t)tam_bloque)
			{
				free(cero);
				return false;
			}
		}
		free(cero);
		if (ftruncate(fileno(volumen), (off_t)cant_bloques * tam_bloque) != 0 || fflush(volumen) != 0)
			return false;
		log_info(logger_storage, "Filesystem FAT32_TRAIN formateado en %s", path_volumen);
	}
	else
	{
		t_superbloque superbloque;
		if (fseek(volumen, 0, SEEK_SET) != 0 ||
			fread(&superbloque, sizeof(superbloque), 1, volumen) != 1 ||
			memcmp(superbloque.magic, MAGIC_FILESYSTEM, sizeof(superbloque.magic)) != 0 ||
			superbloque.tamanio_bloque != (uint32_t)tam_bloque ||
			superbloque.cantidad_bloques != (uint32_t)cant_bloques ||
			superbloque.bloques_directorio != (uint32_t)bloques_directorio)
			return false;
		for (uint32_t i = 0; i < (uint32_t)cant_bloques; i++)
			if (fseek(volumen, offset_fat(i), SEEK_SET) != 0 || fread(&fat[i], sizeof(uint32_t), 1, volumen) != 1)
				return false;
		for (uint32_t i = 0; i < cantidad_entradas; i++)
			if (fseek(volumen, offset_directorio(i), SEEK_SET) != 0 ||
				fread(&directorio[i], sizeof(t_entrada_directorio), 1, volumen) != 1)
				return false;
	}
	return true;
}

void ejecutar_comando_filesystem(const char *linea)
{
	char *copia = strdup(linea);
	if (copia == NULL)
		return;
	char *comando = strtok(copia, " \t\r\n");
	if (comando == NULL)
	{
		free(copia);
		return;
	}
	pthread_mutex_lock(&mutex_filesystem);
	if (strcmp(comando, "INFO") == 0)
	{
		printf("FAT32_TRAIN - Bloque=%d - Bloques=%d - Directorio=%d - FAT=%u - Datos desde=%u\n",
			   tam_bloque, cant_bloques, bloques_directorio, bloques_fat, primer_bloque_datos);
	}
	else if (strcmp(comando, "LS") == 0)
	{
		for (uint32_t i = 0; i < cantidad_entradas; i++)
			if (directorio[i].ocupado)
				printf("%u: %s - Tamaño=%u - Primer bloque=0x%08X\n", i,
					   directorio[i].nombre, directorio[i].tamanio, directorio[i].primer_bloque);
	}
	else if (strcmp(comando, "CAT") == 0)
	{
		char *nombre = strtok(NULL, " \t\r\n");
		char *cantidad_txt = strtok(NULL, " \t\r\n");
		uint8_t *datos = NULL;
		uint32_t tamanio = 0;
		if (nombre != NULL && cantidad_txt != NULL && cargar_archivo(nombre, &datos, &tamanio))
		{
			uint32_t cantidad = (uint32_t)strtoul(cantidad_txt, NULL, 10);
			if (cantidad > tamanio) cantidad = tamanio;
			for (uint32_t i = 0; i < cantidad; i++) printf("%02X", datos[i]);
			printf("\n");
			free(datos);
		}
		else printf("Checkpoint no encontrado o volumen ilegible\n");
	}
	else if (strcmp(comando, "WRITE") == 0)
	{
		char *nombre = strtok(NULL, " \t\r\n");
		char *hex = strtok(NULL, " \t\r\n");
		if (nombre != NULL && hex != NULL && strlen(hex) <= 40 && strlen(hex) % 2 == 0)
		{
			size_t bytes = strlen(hex) / 2;
			uint8_t datos[20];
			bool valido = true;
			for (size_t i = 0; i < bytes; i++)
			{
				char par[3] = {hex[2 * i], hex[2 * i + 1], '\0'};
				char *fin;
				unsigned long valor = strtoul(par, &fin, 16);
				if (*fin != '\0') valido = false;
				datos[i] = (uint8_t)valor;
			}
			printf(valido && guardar_archivo(nombre, datos, (uint32_t)bytes) ?
				   "Guardado\n" : "No se pudo guardar\n");
		}
		else printf("Uso: WRITE <nombre> <hexContent> (hasta 20 bytes)\n");
	}
	else if (strcmp(comando, "RM") == 0)
	{
		char *nombre = strtok(NULL, " \t\r\n");
		printf(nombre != NULL && eliminar_archivo(nombre) ? "Eliminado\n" : "Checkpoint no encontrado\n");
	}
	else
		printf("Comandos: INFO, LS, CAT <nombre> <bytes>, WRITE <nombre> <hex>, RM <nombre>\n");
	fflush(stdout);
	pthread_mutex_unlock(&mutex_filesystem);
	free(copia);
}

void destruir_filesystem(void)
{
	if (volumen != NULL)
		fclose(volumen);
	free(path_volumen);
	free(fat);
	free(directorio);
	volumen = NULL;
	path_volumen = NULL;
	fat = NULL;
	directorio = NULL;
}
