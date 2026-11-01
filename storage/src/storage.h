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

void leer_config_storage(t_config *config);
bool inicializar_filesystem(void);
void ejecutar_comando_filesystem(const char *linea);
void destruir_filesystem(void);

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

void liberar_recursos(int signal);

#endif
