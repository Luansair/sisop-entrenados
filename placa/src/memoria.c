#include "placa.h"
#include <errno.h>
#include <sys/stat.h>

typedef struct t_pagina
{
	uint32_t jid;
	uint32_t numero;
	uint32_t slot_offload;
	int marco;
	bool lockeada;
	bool referenciada;
	bool modificada;
	uint64_t ultimo_uso;
} t_pagina;

typedef struct t_asignacion
{
	uint32_t pagina_inicial;
	uint32_t cantidad_paginas;
	uint32_t tamanio;
	struct t_asignacion *siguiente;
} t_asignacion;

typedef struct t_job_memoria
{
	uint32_t jid;
	char **instrucciones;
	size_t cantidad_instrucciones;
	t_pagina **paginas;
	size_t capacidad_paginas;
	size_t paginas_asignadas;
	t_asignacion *asignaciones;
	struct t_job_memoria *siguiente;
} t_job_memoria;

static uint8_t *memoria;
static FILE *archivo_offload;
static bool *slots_ocupados;
static size_t cantidad_frames;
static size_t cantidad_slots;
static t_pagina **duenios_marco;
static size_t mano_clock;
static uint64_t reloj_uso;
static t_job_memoria *jobs;
static pthread_mutex_t mutex_memoria = PTHREAD_MUTEX_INITIALIZER;

static t_job_memoria *buscar_job(uint32_t jid)
{
	for (t_job_memoria *job = jobs; job != NULL; job = job->siguiente)
		if (job->jid == jid)
			return job;
	return NULL;
}

static t_pagina *buscar_pagina(uint32_t jid, uint32_t numero)
{
	t_job_memoria *job = buscar_job(jid);
	if (job == NULL || numero >= job->capacidad_paginas)
		return NULL;
	return job->paginas[numero];
}

static bool cargar_instrucciones(const char *path, char ***lineas, size_t *cantidad)
{
	FILE *archivo = fopen(path, "r");
	if (archivo == NULL)
		return false;

	char **resultado = NULL;
	size_t total = 0, capacidad = 0, capacidad_linea = 0;
	char *linea = NULL;
	ssize_t leidos;
	while ((leidos = getline(&linea, &capacidad_linea, archivo)) != -1)
	{
		while (leidos > 0 && (linea[leidos - 1] == '\n' || linea[leidos - 1] == '\r'))
			linea[--leidos] = '\0';
		if (leidos == 0)
			continue;
		if (total == capacidad)
		{
			capacidad = capacidad == 0 ? 16 : capacidad * 2;
			resultado = realloc(resultado, capacidad * sizeof(char *));
		}
		resultado[total++] = strdup(linea);
	}
	free(linea);
	fclose(archivo);
	*lineas = resultado;
	*cantidad = total;
	return true;
}

bool inicializar_memoria(void)
{
	if (tam_pagina <= 0 || (tam_pagina & (tam_pagina - 1)) != 0 || tam_memoria < tam_pagina || tam_offload < tam_pagina ||
		tam_memoria % tam_pagina != 0 || tam_offload % tam_pagina != 0)
		return false;

	memoria = calloc(1, (size_t)tam_memoria);
	cantidad_frames = (size_t)tam_memoria / (size_t)tam_pagina;
	cantidad_slots = (size_t)tam_offload / (size_t)tam_pagina;
	duenios_marco = calloc(cantidad_frames, sizeof(t_pagina *));
	slots_ocupados = calloc(cantidad_slots, sizeof(bool));
	if (memoria == NULL || duenios_marco == NULL || slots_ocupados == NULL)
		return false;

	archivo_offload = fopen(path_offload, "wb+");
	if (archivo_offload == NULL)
		return false;
	if (ftruncate(fileno(archivo_offload), tam_offload) != 0)
		return false;
	return true;
}

bool crear_job_memoria(uint32_t jid, const char *path)
{
	char *ruta = NULL;
	if (path[0] == '/')
		ruta = strdup(path);
	else
	{
		size_t largo = strlen(path_instrucciones) + strlen(path) + 2;
		ruta = malloc(largo);
		if (ruta != NULL)
			snprintf(ruta, largo, "%s%s%s", path_instrucciones,
					 path_instrucciones[strlen(path_instrucciones) - 1] == '/' ? "" : "/", path);
	}
	if (ruta == NULL)
		return false;

	char **instrucciones = NULL;
	size_t cantidad = 0;
	bool leido = cargar_instrucciones(ruta, &instrucciones, &cantidad);
	if (!leido)
		log_error(logger_placa, "## JID: %u - No se pudo abrir el pseudocódigo <%s>", jid, ruta);
	free(ruta);
	if (!leido)
		return false;

	t_job_memoria *job = calloc(1, sizeof(t_job_memoria));
	if (job == NULL)
	{
		for (size_t i = 0; i < cantidad; i++)
			free(instrucciones[i]);
		free(instrucciones);
		return false;
	}
	job->jid = jid;
	job->instrucciones = instrucciones;
	job->cantidad_instrucciones = cantidad;

	pthread_mutex_lock(&mutex_memoria);
	if (buscar_job(jid) != NULL)
	{
		pthread_mutex_unlock(&mutex_memoria);
		for (size_t i = 0; i < cantidad; i++)
			free(instrucciones[i]);
		free(instrucciones);
		free(job);
		return false;
	}
	job->siguiente = jobs;
	jobs = job;
	pthread_mutex_unlock(&mutex_memoria);
	usleep((useconds_t)retardo_memoria * 1000);
	log_info(logger_placa, "## JID: %u - Job Creado", jid);
	return true;
}

static int obtener_marco_libre(void)
{
	for (size_t i = 0; i < cantidad_frames; i++)
		if (duenios_marco[i] == NULL)
			return (int)i;
	return -1;
}

static int elegir_victima(void)
{
	if (strcmp(algoritmo_reemplazo, "LRU") == 0)
	{
		int victima = -1;
		uint64_t menor = UINT64_MAX;
		for (size_t i = 0; i < cantidad_frames; i++)
			if (duenios_marco[i] != NULL && !duenios_marco[i]->lockeada &&
				duenios_marco[i]->ultimo_uso < menor)
			{
				victima = (int)i;
				menor = duenios_marco[i]->ultimo_uso;
			}
		return victima;
	}

	for (int vuelta = 0; vuelta < 4; vuelta++)
		for (size_t i = 0; i < cantidad_frames; i++)
		{
			size_t indice = (mano_clock + i) % cantidad_frames;
			t_pagina *pagina = duenios_marco[indice];
			if (pagina == NULL || pagina->lockeada)
				continue;
			if (!pagina->referenciada && (vuelta % 2 == 1 ? pagina->modificada : !pagina->modificada))
			{
				mano_clock = (indice + 1) % cantidad_frames;
				return (int)indice;
			}
			if (vuelta % 2 == 1)
				pagina->referenciada = false;
		}
	return -1;
}

static bool volcar_pagina(t_pagina *pagina, int marco)
{
	if (!pagina->modificada)
		return true;
	usleep((useconds_t)retardo_offload * 1000);
	if (fseek(archivo_offload, (long)pagina->slot_offload * tam_pagina, SEEK_SET) != 0 ||
		fwrite(memoria + (size_t)marco * tam_pagina, 1, tam_pagina, archivo_offload) != (size_t)tam_pagina ||
		fflush(archivo_offload) != 0)
		return false;
	log_info(logger_placa, "## JID: %u - Bajada al Offload - Página: %u",
			 pagina->jid, pagina->numero);
	pagina->modificada = false;
	return true;
}

bool cargar_pagina_job(uint32_t jid, uint32_t numero)
{
	pthread_mutex_lock(&mutex_memoria);
	t_pagina *pagina = buscar_pagina(jid, numero);
	if (pagina == NULL)
	{
		pthread_mutex_unlock(&mutex_memoria);
		return false;
	}
	if (pagina->marco >= 0)
	{
		pthread_mutex_unlock(&mutex_memoria);
		return true;
	}

	int marco = obtener_marco_libre();
	if (marco < 0)
		marco = elegir_victima();
	if (marco < 0)
	{
		pthread_mutex_unlock(&mutex_memoria);
		return false;
	}

	t_pagina *victima = duenios_marco[marco];
	if (victima != NULL)
	{
		if (!volcar_pagina(victima, marco))
		{
			pthread_mutex_unlock(&mutex_memoria);
			return false;
		}
		log_info(logger_placa, "## Reemplazo - Marco: %d - JID Víctima: %u - Página Víctima: %u",
				 marco, victima->jid, victima->numero);
		victima->marco = -1;
	}

	usleep((useconds_t)retardo_offload * 1000);
	if (fseek(archivo_offload, (long)pagina->slot_offload * tam_pagina, SEEK_SET) != 0 ||
		fread(memoria + (size_t)marco * tam_pagina, 1, tam_pagina, archivo_offload) != (size_t)tam_pagina)
	{
		pthread_mutex_unlock(&mutex_memoria);
		return false;
	}
	pagina->marco = marco;
	pagina->referenciada = false;
	pagina->modificada = false;
	pagina->ultimo_uso = ++reloj_uso;
	duenios_marco[marco] = pagina;
	log_info(logger_placa, "## JID: %u - Subida a Memoria - Página: %u - Marco: %d", jid, numero, marco);
	pthread_mutex_unlock(&mutex_memoria);
	usleep((useconds_t)retardo_memoria * 1000);
	return true;
}

bool obtener_marco_job(uint32_t jid, uint32_t numero, uint32_t *marco, t_resultado_memoria *resultado)
{
	pthread_mutex_lock(&mutex_memoria);
	t_pagina *pagina = buscar_pagina(jid, numero);
	if (pagina == NULL)
	{
		*resultado = RESULTADO_ERROR;
		pthread_mutex_unlock(&mutex_memoria);
		usleep((useconds_t)retardo_memoria * 1000);
		return true;
	}
	if (pagina->marco < 0)
	{
		*resultado = RESULTADO_PAGE_FAULT;
		pthread_mutex_unlock(&mutex_memoria);
		usleep((useconds_t)retardo_memoria * 1000);
		return true;
	}
	pagina->lockeada = true;
	pagina->referenciada = true;
	pagina->ultimo_uso = ++reloj_uso;
	*marco = (uint32_t)pagina->marco;
	*resultado = RESULTADO_OK;
	pthread_mutex_unlock(&mutex_memoria);
	usleep((useconds_t)retardo_memoria * 1000);
	return true;
}

bool asignar_memoria_job(uint32_t jid, uint32_t tamanio, uint32_t *direccion)
{
	if (tamanio == 0)
		return false;
	uint32_t paginas_necesarias = (uint32_t)(((uint64_t)tamanio + (uint32_t)tam_pagina - 1) / (uint32_t)tam_pagina);
	pthread_mutex_lock(&mutex_memoria);
	t_job_memoria *job = buscar_job(jid);
	if (job == NULL)
	{
		pthread_mutex_unlock(&mutex_memoria);
		return false;
	}

	uint32_t inicio = 0, consecutivas = 0;
	size_t limite_busqueda = job->capacidad_paginas + (size_t)paginas_necesarias;
	for (size_t i = 0; i <= limite_busqueda; i++)
	{
		if (i >= job->capacidad_paginas || job->paginas[i] == NULL)
		{
			if (consecutivas++ == 0)
				inicio = (uint32_t)i;
			if (consecutivas == paginas_necesarias)
				break;
		}
		else
			consecutivas = 0;
		if (i == limite_busqueda)
		{
			pthread_mutex_unlock(&mutex_memoria);
			return false;
		}
	}

	if (((uint64_t)inicio + paginas_necesarias) * (uint32_t)tam_pagina > (uint64_t)UINT32_MAX + 1)
	{
		pthread_mutex_unlock(&mutex_memoria);
		return false;
	}

	uint32_t *slots = malloc(paginas_necesarias * sizeof(uint32_t));
	t_pagina **nuevas = calloc(paginas_necesarias, sizeof(t_pagina *));
	t_asignacion *asignacion = malloc(sizeof(t_asignacion));
	if (slots == NULL || nuevas == NULL || asignacion == NULL)
	{
		free(slots); free(nuevas); free(asignacion);
		pthread_mutex_unlock(&mutex_memoria);
		return false;
	}
	uint32_t encontrados = 0;
	for (uint32_t i = 0; i < cantidad_slots && encontrados < paginas_necesarias; i++)
		if (!slots_ocupados[i])
			slots[encontrados++] = i;
	if (encontrados != paginas_necesarias)
	{
		free(slots); free(nuevas); free(asignacion);
		pthread_mutex_unlock(&mutex_memoria);
		return false;
	}
	for (uint32_t i = 0; i < paginas_necesarias; i++)
	{
		nuevas[i] = calloc(1, sizeof(t_pagina));
		if (nuevas[i] == NULL)
		{
			for (uint32_t j = 0; j < i; j++) free(nuevas[j]);
			free(slots); free(nuevas); free(asignacion);
			pthread_mutex_unlock(&mutex_memoria);
			return false;
		}
		nuevas[i]->jid = jid;
		nuevas[i]->numero = inicio + i;
		nuevas[i]->slot_offload = slots[i];
		nuevas[i]->marco = -1;
		usleep((useconds_t)retardo_offload * 1000);
		uint8_t *ceros = calloc(1, (size_t)tam_pagina);
		if (ceros == NULL ||
			fseek(archivo_offload, (long)slots[i] * tam_pagina, SEEK_SET) != 0 ||
			fwrite(ceros, 1, (size_t)tam_pagina, archivo_offload) != (size_t)tam_pagina)
		{
			free(ceros);
			for (uint32_t j = 0; j <= i; j++) free(nuevas[j]);
			free(slots); free(nuevas); free(asignacion);
			pthread_mutex_unlock(&mutex_memoria);
			return false;
		}
		free(ceros);

	}
	fflush(archivo_offload);
	size_t nueva_capacidad = (size_t)inicio + paginas_necesarias;
	if (nueva_capacidad > job->capacidad_paginas)
	{
		t_pagina **paginas = realloc(job->paginas, nueva_capacidad * sizeof(t_pagina *));
		if (paginas == NULL)
		{
			for (uint32_t i = 0; i < paginas_necesarias; i++)
			{
				slots_ocupados[slots[i]] = false;
				free(nuevas[i]);
			}
			free(slots); free(nuevas); free(asignacion);
			pthread_mutex_unlock(&mutex_memoria);
			return false;
		}
		memset(paginas + job->capacidad_paginas, 0,
			   (nueva_capacidad - job->capacidad_paginas) * sizeof(t_pagina *));
		job->paginas = paginas;
		job->capacidad_paginas = nueva_capacidad;
	}
	for (uint32_t i = 0; i < paginas_necesarias; i++) {
        slots_ocupados[slots[i]] = true;
        job->paginas[inicio + i] = nuevas[i];
    }
	free(slots);
	free(nuevas);
	asignacion->pagina_inicial = inicio;
	asignacion->cantidad_paginas = paginas_necesarias;
	asignacion->tamanio = tamanio;
	asignacion->siguiente = job->asignaciones;
	job->asignaciones = asignacion;
	job->paginas_asignadas += paginas_necesarias;
	*direccion = inicio * (uint32_t)tam_pagina;
	pthread_mutex_unlock(&mutex_memoria);
	usleep((useconds_t)retardo_memoria * 1000);
	log_info(logger_placa, "## JID: %u - Asignación - Dirección Lógica: %u - Tamaño: %u", jid, *direccion, tamanio);
	return true;
}

bool liberar_memoria_job(uint32_t jid, uint32_t direccion)
{
	pthread_mutex_lock(&mutex_memoria);
	t_job_memoria *job = buscar_job(jid);
	uint32_t inicio = direccion / (uint32_t)tam_pagina;
	if (job == NULL || direccion % (uint32_t)tam_pagina != 0)
	{
		pthread_mutex_unlock(&mutex_memoria);
		return false;
	}
	t_asignacion **actual = &job->asignaciones;
	while (*actual != NULL && (*actual)->pagina_inicial != inicio)
		actual = &(*actual)->siguiente;
	if (*actual == NULL)
	{
		pthread_mutex_unlock(&mutex_memoria);
		return false;
	}
	t_asignacion *asignacion = *actual;
	*actual = asignacion->siguiente;
	uint32_t tamanio = asignacion->tamanio;
	for (uint32_t i = 0; i < asignacion->cantidad_paginas; i++)
	{
		t_pagina *pagina = job->paginas[inicio + i];
		if (pagina->marco >= 0)
		{
			duenios_marco[pagina->marco] = NULL;
			memset(memoria + (size_t)pagina->marco * tam_pagina, 0, tam_pagina);
		}
		slots_ocupados[pagina->slot_offload] = false;
		free(pagina);
		job->paginas[inicio + i] = NULL;
		job->paginas_asignadas--;
	}
	free(asignacion);
	pthread_mutex_unlock(&mutex_memoria);
	usleep((useconds_t)retardo_memoria * 1000);
	log_info(logger_placa, "## JID: %u - Liberación - Dirección Lógica: %u - Tamaño: %u", jid, direccion, tamanio);
	return true;
}

bool leer_memoria_job(uint32_t jid, uint32_t direccion, uint32_t tamanio, void **contenido)
{
	pthread_mutex_lock(&mutex_memoria);
	if ((uint64_t)direccion + tamanio > (uint64_t)tam_memoria)
	{
		pthread_mutex_unlock(&mutex_memoria);
		return false;
	}
	uint8_t *datos = malloc(tamanio);
	if (datos == NULL)
	{
		pthread_mutex_unlock(&mutex_memoria);
		return false;
	}
	for (uint32_t i = 0; i < tamanio; i++)
	{
		size_t marco = (direccion + i) / (uint32_t)tam_pagina;
		size_t desplazamiento = (direccion + i) % (uint32_t)tam_pagina;
		t_pagina *pagina = duenios_marco[marco];
		if (pagina == NULL || !pagina->lockeada || pagina->jid != jid)
		{
			free(datos);
			pthread_mutex_unlock(&mutex_memoria);
			return false;
		}
		pagina->referenciada = true;
		pagina->ultimo_uso = ++reloj_uso;
		datos[i] = memoria[marco * tam_pagina + desplazamiento];
	}
	pthread_mutex_unlock(&mutex_memoria);
	usleep((useconds_t)retardo_memoria * 1000);
	*contenido = datos;
	log_info(logger_placa, "## JID: %u - Lectura - Dir. Física: %u - Tamaño: %u", jid, direccion, tamanio);
	return true;
}

bool escribir_memoria_job(uint32_t jid, uint32_t direccion, uint32_t tamanio, const void *contenido)
{
	pthread_mutex_lock(&mutex_memoria);
	if ((uint64_t)direccion + tamanio > (uint64_t)tam_memoria)
	{
		pthread_mutex_unlock(&mutex_memoria);
		return false;
	}
	for (uint32_t i = 0; i < tamanio; i++)
	{
		size_t marco = (direccion + i) / (uint32_t)tam_pagina;
		size_t desplazamiento = (direccion + i) % (uint32_t)tam_pagina;
		t_pagina *pagina = duenios_marco[marco];
		if (pagina == NULL || !pagina->lockeada || pagina->jid != jid)
		{
			pthread_mutex_unlock(&mutex_memoria);
			return false;
		}
		memoria[marco * tam_pagina + desplazamiento] = ((const uint8_t *)contenido)[i];
		pagina->referenciada = true;
		pagina->modificada = true;
		pagina->ultimo_uso = ++reloj_uso;
	}
	pthread_mutex_unlock(&mutex_memoria);
	usleep((useconds_t)retardo_memoria * 1000);
	log_info(logger_placa, "## JID: %u - Escritura - Dir. Física: %u - Tamaño: %u", jid, direccion, tamanio);
	return true;
}

void deslockear_paginas_job(uint32_t jid)
{
	pthread_mutex_lock(&mutex_memoria);
	t_job_memoria *job = buscar_job(jid);
	if (job != NULL)
		for (size_t i = 0; i < job->capacidad_paginas; i++)
			if (job->paginas[i] != NULL)
				job->paginas[i]->lockeada = false;
	pthread_mutex_unlock(&mutex_memoria);
	log_info(logger_placa, "## (%u) - Deslockeo de páginas", jid);
}

bool obtener_instruccion_job(uint32_t jid, uint32_t pc, char **instruccion)
{
	pthread_mutex_lock(&mutex_memoria);
	t_job_memoria *job = buscar_job(jid);
	if (job == NULL || pc >= job->cantidad_instrucciones)
	{
		pthread_mutex_unlock(&mutex_memoria);
		return false;
	}
	*instruccion = strdup(job->instrucciones[pc]);
	pthread_mutex_unlock(&mutex_memoria);
	log_info(logger_placa, "## JID: %u - Obtener instrucción: %u - Instrucción: %s", jid, pc, *instruccion);
	return *instruccion != NULL;
}

bool finalizar_job_memoria(uint32_t jid)
{
	pthread_mutex_lock(&mutex_memoria);
	t_job_memoria **actual = &jobs;
	while (*actual != NULL && (*actual)->jid != jid)
		actual = &(*actual)->siguiente;
	if (*actual == NULL)
	{
		pthread_mutex_unlock(&mutex_memoria);
		return false;
	}
	t_job_memoria *job = *actual;
	*actual = job->siguiente;
	for (size_t i = 0; i < job->capacidad_paginas; i++)
		if (job->paginas[i] != NULL)
		{
			t_pagina *pagina = job->paginas[i];
			if (pagina->marco >= 0)
				duenios_marco[pagina->marco] = NULL;
			slots_ocupados[pagina->slot_offload] = false;
			free(pagina);
		}
	for (size_t i = 0; i < job->cantidad_instrucciones; i++)
		free(job->instrucciones[i]);
	free(job->instrucciones);
	free(job->paginas);
	while (job->asignaciones != NULL)
	{
		t_asignacion *siguiente = job->asignaciones->siguiente;
		free(job->asignaciones);
		job->asignaciones = siguiente;
	}
	free(job);
	pthread_mutex_unlock(&mutex_memoria);
	usleep((useconds_t)retardo_memoria * 1000);
	return true;
}

void mostrar_info_memoria(void)
{
	pthread_mutex_lock(&mutex_memoria);
	size_t libres = 0, lockeados = 0, offload_usado = 0, jobs_actuales = 0;
	for (size_t i = 0; i < cantidad_frames; i++)
	{
		if (duenios_marco[i] == NULL) libres++;
		else if (duenios_marco[i]->lockeada) lockeados++;
	}
	for (size_t i = 0; i < cantidad_slots; i++)
		if (slots_ocupados[i]) offload_usado++;
	for (t_job_memoria *job = jobs; job != NULL; job = job->siguiente) jobs_actuales++;
	printf("Memoria: %.1f%% ocupada | Offload: %.1f%% ocupado | Frames: libres=%zu lockeados=%zu totales=%zu | Jobs=%zu\n",
		   cantidad_frames == 0 ? 0.0 : 100.0 * (cantidad_frames - libres) / cantidad_frames,
		   cantidad_slots == 0 ? 0.0 : 100.0 * offload_usado / cantidad_slots,
		   libres, lockeados, cantidad_frames, jobs_actuales);
	pthread_mutex_unlock(&mutex_memoria);
}

void mostrar_jobs_memoria(void)
{
	pthread_mutex_lock(&mutex_memoria);
	for (t_job_memoria *job = jobs; job != NULL; job = job->siguiente)
	{
		size_t residentes = 0;
		for (size_t i = 0; i < job->capacidad_paginas; i++)
			if (job->paginas[i] != NULL && job->paginas[i]->marco >= 0)
				residentes++;
		printf("JID=%u - Residentes=%zu - Totales=%zu\n",
			   job->jid, residentes, job->paginas_asignadas);
	}
	pthread_mutex_unlock(&mutex_memoria);
}

void destruir_memoria(void)
{
	while (jobs != NULL)
		finalizar_job_memoria(jobs->jid);
	if (archivo_offload != NULL)
		fclose(archivo_offload);
	free(slots_ocupados);
	free(duenios_marco);
	free(memoria);
	archivo_offload = NULL;
	slots_ocupados = NULL;
	duenios_marco = NULL;
	memoria = NULL;
}
