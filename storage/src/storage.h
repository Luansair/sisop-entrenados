#ifndef STORAGE_H_
#define STORAGE_H_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <pthread.h>
#include <commons/log.h>
#include <commons/config.h>
#include "../../utils/src/utils/shared.h"
#include "../../utils/src/utils/conexiones.h"
#include "../../utils/src/utils/configs.h"
#include "../../utils/src/utils/monitoresListas.h"
#include "../../utils/src/utils/monitoresDiccionarios.h"

// ------------------------------ CONFIG ------------------------------

extern t_config *config_storage;
extern t_log *logger_storage;
extern t_log_level log_level;

extern char *puerto_escucha;
extern char *path_storage;
extern int cant_bloques;
extern int tam_bloque;
extern int bloques_directorio;
extern int retardo_acceso_bloque;
extern int retardo_commit;

// ------------------------------ CONEXIONES ------------------------------

extern int socket_escucha_storage;
extern pthread_t hilo_servidor_storage;

// agregado fede

// ------------------------------ FILESYSTEM ------------------------------

#define MAGIC_SIZE     11
#define MAGIC_STR      "FAT32_TRAIN"
#define NOMBRE_MAX     23      // 22 chars + '\0'
#define FIN_CADENA_FAT 0x0FFFFFFF
#define BLOQUE_LIBRE   0

typedef struct __attribute__((packed)) {
    char     firma[MAGIC_SIZE];
    uint32_t tam_bloque;
    uint32_t cant_bloques;
    uint32_t bloques_directorio;
} t_superbloque;

typedef struct __attribute__((packed)) {
    uint8_t  estado;                 // 0 libre, 1 ocupada
    char     nombre[NOMBRE_MAX];
    uint32_t tamanio;
    uint32_t primer_bloque;
} t_entrada_directorio;

// Globals del FS
extern int      fd_volumen;
extern int      fd_journal;
extern uint8_t *volumen_map;         // mmap del volumen completo
extern size_t   volumen_size;        // bytes
extern uint32_t *tabla_fat;          // puntero a la FAT dentro del mmap
extern char    *path_volumen;
extern char    *path_journal;
extern t_superbloque superbloque;
extern pthread_mutex_t mutex_fs;

// Offsets / geometría (helpers públicos usados por la consola)
uint32_t cant_bloques_fat_pub(void);
uint32_t primer_bloque_fat(void);
uint32_t primer_bloque_directorio(void);
uint32_t primer_bloque_datos_pub(void);
uint32_t entradas_directorio(void);
uint64_t offset_bloque(uint32_t nro_bloque);

// fin agregado fede


void leer_config_storage(t_config *config);

// agregado fede

void inicializar_filesystem(void);
void liberar_recursos(int signal);

// Utilidades internas
void escribir_superbloque(void);
void escribir_tabla_fat(void);
void formatear_directorio(void);
void cargar_tabla_fat(void);

int  leer_entrada_directorio(uint32_t indice, t_entrada_directorio *out);
int  escribir_entrada_directorio(uint32_t indice, const t_entrada_directorio *in);
int  buscar_entrada_por_nombre(const char *nombre);

// fin agregado fede


//servidor
/**
 * @brief Crea el servidor multihilo que atiende las conexiones entrantes
 * del Planificador.
 */
void *atender_clientes(void *arg);

/**
 * @brief Hilo por conexión: recibe el HANDSHAKE de identificación y,
 * mientras dure el Checkpoint 1, responde a los paquetes de prueba.
 */
void *atender_cliente(void *arg);

//AGREGADO FEDE

// consola
void *hilo_consola(void *arg);
void cmd_info(void);
void cmd_ls(void);
void cmd_cat(const char *nombre, uint32_t cant_bytes);
void cmd_write(const char *nombre, const char *hexa_content);
void cmd_rm(const char *nombre);

//FIN AGREGADO FEDE

// ESTO ESTABA DE ANTES PÉRO LO PUSE ARRIBA:  void liberar_recursos(int signal);

#endif
