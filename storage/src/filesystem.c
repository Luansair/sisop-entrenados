#include "storage.h"
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <errno.h>
#include <commons/string.h>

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

static t_superbloque *sb_map(void) { return (t_superbloque *)volumen_map; }
static uint8_t *bloque_ptr(uint32_t nro) { return volumen_map + offset_bloque(nro); }
static t_entrada_directorio *dir_base(void) { return (t_entrada_directorio *)bloque_ptr(primer_bloque_directorio()); }

void escribir_superbloque(void)
{
    memset(volumen_map, 0, tam_bloque);
    memcpy(volumen_map, &superbloque, sizeof(t_superbloque));
    log_info(logger_storage, "## Superbloque escrito - firma=%.11s", superbloque.firma);
}

void escribir_tabla_fat(void)
{
    uint32_t primer_datos = primer_bloque_datos_pub();
    for (uint32_t i = 0; i < (uint32_t)cant_bloques; i++) {
        uint32_t valor = (i < primer_datos) ? BLOQUE_RESERVADO : BLOQUE_LIBRE;
        tabla_fat[i] = valor;
    }
    log_info(logger_storage, "## FAT formateada - bloques_totales=%u", cant_bloques);
}

void cargar_tabla_fat(void)
{
    tabla_fat = (uint32_t *)bloque_ptr(primer_bloque_fat());
}

void formatear_directorio(void)
{
    uint64_t bytes_directorio = (uint64_t)bloques_directorio * tam_bloque;
    memset(bloque_ptr(primer_bloque_directorio()), 0, bytes_directorio);
    log_info(logger_storage, "## Directorio formateado - entradas=%u", entradas_directorio());
}

int leer_entrada_directorio(uint32_t indice, t_entrada_directorio *out)
{
    if (indice >= entradas_directorio()) return -1;
    fs_delay();
    *out = dir_base()[indice];
    return 0;
}

int escribir_entrada_directorio(uint32_t indice, const t_entrada_directorio *in)
{
    if (indice >= entradas_directorio()) return -1;
    fs_delay();
    dir_base()[indice] = *in;
    return 0;
}

int buscar_entrada_por_nombre(const char *nombre)
{
    t_entrada_directorio *dir = dir_base();
    uint32_t total = entradas_directorio();
    for (uint32_t i = 0; i < total; i++) {
        fs_delay();
        if (dir[i].estado == 1 && strncmp(dir[i].nombre, nombre, NOMBRE_MAX) == 0)
            return (int)i;
    }
    return -1;
}

bool inicializar_filesystem(void)
{
    if (!path_storage || !*path_storage || tam_bloque < 32 ||
        (tam_bloque & (tam_bloque - 1)) != 0 || cant_bloques <= 0 ||
        bloques_directorio <= 0 || retardo_acceso_bloque < 0 || retardo_commit < 0)
        return false;
    if ((uint64_t)1 + cant_bloques_fat() + bloques_directorio >= (uint32_t)cant_bloques)
        return false;
    if (mkdir(path_storage, 0755) != 0 && errno != EEXIST)
        return false;
    path_volumen = string_from_format("%s/volumen.bin", path_storage);
    path_journal = string_from_format("%s/journal.txt", path_storage);

    fd_volumen = open(path_volumen, O_RDWR | O_CREAT, 0644);
    if (fd_volumen < 0) {
        log_error(logger_storage, "No se pudo abrir/crear volumen: %s", strerror(errno));
        destruir_filesystem(); return false;
    }

    struct stat st;
    if (fstat(fd_volumen, &st) != 0) { destruir_filesystem(); return false; }
    bool existe = st.st_size != 0;
    if (existe && (uint64_t)st.st_size != (uint64_t)cant_bloques * tam_bloque) {
        log_error(logger_storage, "El tamaño del volumen no coincide con la configuración");
        destruir_filesystem(); return false;
    }
    volumen_size = (size_t)cant_bloques * tam_bloque;

    if (!existe) {
        if (ftruncate(fd_volumen, (off_t)volumen_size) != 0) {
            log_error(logger_storage, "ftruncate falló: %s", strerror(errno));
            destruir_filesystem(); return false;
        }
    }

    volumen_map = mmap(NULL, volumen_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd_volumen, 0);
    if (volumen_map == MAP_FAILED) {
        log_error(logger_storage, "mmap falló: %s", strerror(errno));
        destruir_filesystem(); return false;
    }

    if (!existe) {
        log_info(logger_storage, "## Formateando volumen nuevo: %s", path_volumen);
        memset(&superbloque, 0, sizeof(superbloque));
        memcpy(superbloque.firma, MAGIC_STR, MAGIC_SIZE);
        superbloque.tam_bloque         = tam_bloque;
        superbloque.cant_bloques       = cant_bloques;
        superbloque.bloques_directorio = bloques_directorio;

        cargar_tabla_fat();
        escribir_superbloque();
        escribir_tabla_fat();
        formatear_directorio();

        msync(volumen_map, volumen_size, MS_SYNC);
        fsync(fd_volumen);
    } else {
        memcpy(&superbloque, sb_map(), sizeof(superbloque));
        if (memcmp(superbloque.firma, MAGIC_STR, MAGIC_SIZE) != 0 || superbloque.tam_bloque != (uint32_t)tam_bloque || superbloque.cant_bloques != (uint32_t)cant_bloques || superbloque.bloques_directorio != (uint32_t)bloques_directorio) {
            log_error(logger_storage, "Superbloque incompatible (%.11s).", superbloque.firma);
            destruir_filesystem(); return false;
        }
        cargar_tabla_fat();
    }

    /* Normalize metadata markers from volumes formatted by the previous version. */
    for (uint32_t i = 0; i < primer_bloque_datos_pub(); i++)
        if (tabla_fat[i] == FIN_CADENA_FAT) fs_fat_write(i, BLOQUE_RESERVADO);

    fd_journal = open(path_journal, O_RDWR | O_CREAT | O_APPEND, 0644);
    if (fd_journal < 0) {
        log_error(logger_storage, "No se pudo abrir/crear journal: %s", strerror(errno));
        destruir_filesystem(); return false;
    } else {
        log_info(logger_storage, "## Journal abierto: %s", path_journal);
        recuperar_journal();
    }
    return true;
}

void destruir_filesystem(void)
{
    pthread_mutex_lock(&mutex_fs);
    if (volumen_map && volumen_map != MAP_FAILED) {
        sincronizar_volumen();
        munmap(volumen_map, volumen_size);
    }
    volumen_map = NULL;
    tabla_fat = NULL;
    if (fd_volumen != -1) close(fd_volumen);
    if (fd_journal != -1) close(fd_journal);
    fd_volumen = fd_journal = -1;
    free(path_volumen);
    free(path_journal);
    path_volumen = path_journal = NULL;
    pthread_mutex_unlock(&mutex_fs);
}
