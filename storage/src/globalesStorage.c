#include "storage.h"
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <commons/string.h>

t_config *config_storage;
t_log *logger_storage;
t_log_level log_level;

char *puerto_escucha;
char *path_storage;
int cant_bloques;
int tam_bloque;
int bloques_directorio;
int retardo_acceso_bloque;
int retardo_commit;

int socket_escucha_storage = -1;
pthread_t hilo_servidor_storage;

// ---------- FS globals ----------
int      fd_volumen  = -1;
int      fd_journal  = -1;
uint8_t *volumen_map = NULL;
size_t   volumen_size = 0;
uint32_t *tabla_fat  = NULL;
char    *path_volumen = NULL;
char    *path_journal = NULL;
t_superbloque superbloque;
pthread_mutex_t mutex_fs = PTHREAD_MUTEX_INITIALIZER;

void leer_config_storage(t_config *config)
{
    puerto_escucha        = config_get_string_value(config, "PUERTO_ESCUCHA");
    log_level             = log_level_from_string(config_get_string_value(config, "LOG_LEVEL"));
    path_storage          = config_get_string_value(config, "PATH_STORAGE");
    cant_bloques          = config_get_int_value(config, "CANT_BLOQUES");
    tam_bloque            = config_get_int_value(config, "TAM_BLOQUE");
    bloques_directorio    = config_get_int_value(config, "BLOQUES_DIRECTORIO");
    retardo_acceso_bloque = config_get_int_value(config, "RETARDO_ACCESO_BLOQUE");
    retardo_commit        = config_get_int_value(config, "RETARDO_COMMIT");
}

void liberar_recursos(int signal)
{
    if (signal != SIGINT) return;

    log_info(logger_storage, "## Apagando Storage");
    liberar_conexion(socket_escucha_storage);

    pthread_mutex_lock(&mutex_fs);
    if (volumen_map && volumen_map != MAP_FAILED) {
        msync(volumen_map, volumen_size, MS_SYNC);
        munmap(volumen_map, volumen_size);
        volumen_map = NULL;
    }
    if (fd_volumen != -1) close(fd_volumen);
    if (fd_journal != -1) close(fd_journal);
    free(path_volumen);
    free(path_journal);
    tabla_fat = NULL; 
    pthread_mutex_unlock(&mutex_fs);

    config_destroy(config_storage);
    log_destroy(logger_storage);
    exit(EXIT_SUCCESS);
}