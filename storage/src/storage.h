#ifndef STORAGE_H_
#define STORAGE_H_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <pthread.h>
#include <stdint.h>
#include <stdbool.h>
#include <commons/log.h>
#include <commons/config.h>
#include "../../utils/src/utils/shared.h"
#include "../../utils/src/utils/conexiones.h"
#include "../../utils/src/utils/configs.h"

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

// ------------------------------ ESTRUCTURAS FS ------------------------------

#define MAGIC_SIZE     11
#define MAGIC_STR      "FAT32_TRAIN"
#define NOMBRE_MAX     23
#define FIN_CADENA_FAT 0x0FFFFFFF
#define BLOQUE_LIBRE   0
#define BLOQUE_RESERVADO 0x0FFFFFFE

typedef struct __attribute__((packed)) {
    char     firma[MAGIC_SIZE];
    uint32_t tam_bloque;
    uint32_t cant_bloques;
    uint32_t bloques_directorio;
} t_superbloque;

typedef struct __attribute__((packed)) {
    uint8_t  estado;
    char     nombre[NOMBRE_MAX];
    uint32_t tamanio;
    uint32_t primer_bloque;
} t_entrada_directorio;

// ------------------------------ GLOBALS FS ------------------------------

extern int      fd_volumen;
extern int      fd_journal;
extern uint8_t *volumen_map;
extern size_t   volumen_size;
extern uint32_t *tabla_fat;
extern char    *path_volumen;
extern char    *path_journal;
extern t_superbloque superbloque;
extern pthread_mutex_t mutex_fs;

// ------------------------------ FUNCIONES ------------------------------

uint32_t cant_bloques_fat_pub(void);
uint32_t primer_bloque_fat(void);
uint32_t primer_bloque_directorio(void);
uint32_t primer_bloque_datos_pub(void);
uint32_t entradas_directorio(void);
uint64_t offset_bloque(uint32_t nro_bloque);

void leer_config_storage(t_config *config);
bool inicializar_filesystem(void);
void destruir_filesystem(void);
void liberar_recursos(int signal);

void escribir_superbloque(void);
void escribir_tabla_fat(void);
void formatear_directorio(void);
void cargar_tabla_fat(void);

int  leer_entrada_directorio(uint32_t indice, t_entrada_directorio *out);
int  escribir_entrada_directorio(uint32_t indice, const t_entrada_directorio *in);
int  buscar_entrada_por_nombre(const char *nombre);

void *atender_clientes(void *arg);
void *atender_cliente(void *arg);

void *hilo_consola(void *arg);
void cmd_info(void);
void cmd_ls(void);
void cmd_cat(const char *nombre, uint32_t cant_bytes);
void cmd_write(const char *nombre, const char *hexa_content, bool con_journal);
void cmd_rm(const char *nombre, bool con_journal);

// Journaling
void recuperar_journal(void);
void journal_iniciar_asiento(uint32_t id_asiento);
void journal_registrar_mod_fat(uint32_t id_asiento, uint32_t nro_bloque, uint32_t valor);
void journal_registrar_mod_dir(uint32_t id_asiento, uint32_t idx_dir, t_entrada_directorio *entrada);
void journal_registrar_mod_data(uint32_t id_asiento, uint32_t nro_bloque, const uint8_t *data);
void journal_commit(uint32_t id_asiento);
void journal_applied(uint32_t id_asiento);

extern bool sincronizar_fs;
uint32_t journal_siguiente_id(void);
void sincronizar_volumen(void);
void fs_delay(void);
uint32_t fs_fat_read(uint32_t block);
void fs_fat_write(uint32_t block, uint32_t value);
void fs_data_write(const char *name, uint32_t block, const void *data);
bool fs_guardar(const char *name, const uint8_t *data, uint32_t size);
bool fs_cargar(const char *name, uint8_t **data, uint32_t *size);
bool fs_eliminar(const char *name);
#endif
