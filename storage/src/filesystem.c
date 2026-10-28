// TODO AGREGADO FEDE

#include "storage.h"
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <errno.h>
#include <commons/string.h>

// =================== Geometría ===================

static uint32_t cant_bloques_fat(void)
{
    uint64_t bytes_fat = (uint64_t)cant_bloques * sizeof(uint32_t);
    return (uint32_t)((bytes_fat + tam_bloque - 1) / tam_bloque);
}

uint32_t cant_bloques_fat_pub(void)      { return cant_bloques_fat(); }
uint32_t primer_bloque_fat(void)         { return 1; }
uint32_t primer_bloque_directorio(void)  { return 1 + cant_bloques_fat(); }
uint32_t primer_bloque_datos_pub(void)   { return primer_bloque_directorio() + bloques_directorio; }

uint64_t offset_bloque(uint32_t nro_bloque)
{
    return (uint64_t)nro_bloque * (uint64_t)tam_bloque;
}

uint32_t entradas_directorio(void)
{
    uint64_t bytes_directorio = (uint64_t)bloques_directorio * tam_bloque;
    return (uint32_t)(bytes_directorio / sizeof(t_entrada_directorio));
}

// Helpers de mapeo ---------------------------------------------------

static t_superbloque *sb_map(void)
{
    return (t_superbloque *)volumen_map;
}

static uint8_t *bloque_ptr(uint32_t nro)
{
    return volumen_map + offset_bloque(nro);
}

static t_entrada_directorio *dir_base(void)
{
    return (t_entrada_directorio *)bloque_ptr(primer_bloque_directorio());
}

// =================== Superbloque ===================

void escribir_superbloque(void)
{
    memset(volumen_map, 0, tam_bloque);
    memcpy(volumen_map, &superbloque, sizeof(t_superbloque));

    log_info(logger_storage,
             "## Superbloque escrito - firma=%s tam_bloque=%u cant_bloques=%u bloques_dir=%u",
             superbloque.firma, superbloque.tam_bloque,
             superbloque.cant_bloques, superbloque.bloques_directorio);
}

// =================== FAT ===================

void escribir_tabla_fat(void)
{
    uint32_t primer_datos = primer_bloque_datos_pub();

    for (uint32_t i = 0; i < (uint32_t)cant_bloques; i++) {
        uint32_t valor = (i < primer_datos) ? FIN_CADENA_FAT : BLOQUE_LIBRE;
        tabla_fat[i] = valor;
    }

    log_info(logger_storage,
             "## FAT formateada - bloques_totales=%u bloques_fat=%u primer_datos=%u",
             cant_bloques, cant_bloques_fat(), primer_datos);
}

void cargar_tabla_fat(void)
{
    tabla_fat = (uint32_t *)bloque_ptr(primer_bloque_fat());
    log_debug(logger_storage, "FAT apuntada dentro del mmap (%u entradas válidas)", cant_bloques);
}

// =================== Directorio ===================

void formatear_directorio(void)
{
    uint64_t bytes_directorio = (uint64_t)bloques_directorio * tam_bloque;
    memset(bloque_ptr(primer_bloque_directorio()), 0, bytes_directorio);

    log_info(logger_storage, "## Directorio formateado - entradas=%u", entradas_directorio());
}

int leer_entrada_directorio(uint32_t indice, t_entrada_directorio *out)
{
    if (indice >= entradas_directorio()) return -1;
    *out = dir_base()[indice];
    return 0;
}

int escribir_entrada_directorio(uint32_t indice, const t_entrada_directorio *in)
{
    if (indice >= entradas_directorio()) return -1;
    dir_base()[indice] = *in;
    return 0;
}

int buscar_entrada_por_nombre(const char *nombre)
{
    t_entrada_directorio *dir = dir_base();
    uint32_t total = entradas_directorio();
    for (uint32_t i = 0; i < total; i++) {
        if (dir[i].estado == 1 && strncmp(dir[i].nombre, nombre, NOMBRE_MAX) == 0)
            return (int)i;
    }
    return -1;
}

// =================== Inicialización / Formateo ===================

void inicializar_filesystem(void)
{
    mkdir(path_storage, 0755);

    path_volumen = string_from_format("%s/volumen.bin", path_storage);
    path_journal = string_from_format("%s/journal.txt", path_storage);

    fd_volumen = open(path_volumen, O_RDWR | O_CREAT, 0644);
    if (fd_volumen < 0) {
        log_error(logger_storage, "No se pudo abrir/crear volumen: %s", strerror(errno));
        exit(EXIT_FAILURE);
    }

    struct stat st;
    fstat(fd_volumen, &st);
    bool existe = ((size_t)st.st_size >= (size_t)cant_bloques * tam_bloque);

    volumen_size = (size_t)cant_bloques * tam_bloque;

    // Si no existe o es más chico, lo agrandamos
    if (!existe) {
        if (ftruncate(fd_volumen, (off_t)volumen_size) != 0) {
            log_error(logger_storage, "ftruncate falló: %s", strerror(errno));
            exit(EXIT_FAILURE);
        }
    }

    volumen_map = mmap(NULL, volumen_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd_volumen, 0);
    if (volumen_map == MAP_FAILED) {
        log_error(logger_storage, "mmap falló: %s", strerror(errno));
        exit(EXIT_FAILURE);
    }

    if (!existe) {
        log_info(logger_storage, "## Formateando volumen nuevo: %s", path_volumen);

        memset(&superbloque, 0, sizeof(superbloque));
        memcpy(superbloque.firma, MAGIC_STR, MAGIC_SIZE);
        superbloque.tam_bloque         = tam_bloque;
        superbloque.cant_bloques       = cant_bloques;
        superbloque.bloques_directorio = bloques_directorio;

        // tabla_fat debe apuntar al mmap ANTES de escribirla
        cargar_tabla_fat();

        escribir_superbloque();
        escribir_tabla_fat();
        formatear_directorio();

        msync(volumen_map, volumen_size, MS_SYNC);
        fsync(fd_volumen);
    } else {
        memcpy(&superbloque, sb_map(), sizeof(superbloque));
        if (strncmp(superbloque.firma, MAGIC_STR, MAGIC_SIZE) != 0) {
            log_error(logger_storage,
                      "Firma inválida (%s). ¿Archivo corrupto o de otro FS?",
                      superbloque.firma);
            exit(EXIT_FAILURE);
        }
        log_info(logger_storage,
                 "## Volumen existente validado - tam_bloque=%u cant_bloques=%u bloques_dir=%u",
                 superbloque.tam_bloque, superbloque.cant_bloques,
                 superbloque.bloques_directorio);

        cargar_tabla_fat();
    }

    fd_journal = open(path_journal, O_RDWR | O_CREAT | O_APPEND, 0644);
    if (fd_journal < 0)
        log_error(logger_storage, "No se pudo abrir/crear journal: %s", strerror(errno));
    else
        log_info(logger_storage, "## Journal abierto: %s", path_journal);
}


// FIN AGREGADO TODO FEDE
