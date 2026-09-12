#ifndef PLANIFICADOR_H_
#define PLANIFICADOR_H_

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

extern t_config *config_planificador;
extern t_log *logger_planificador;
extern t_log_level log_level;

extern char *puerto_escucha;
extern char *ip_placa;
extern char *puerto_placa;
extern char *ip_storage;
extern char *puerto_storage;

extern char *algoritmo_planificacion;
extern int rr_quantum;
extern int estimacion_inicial;
extern double hrrn_alfa;
extern int grado_multiprogramacion;
extern char *path_datos;
extern int retardo_loader;
extern char *path_reportes;

// ------------------------------ CONEXIONES ------------------------------

extern int socket_placa;
extern int socket_storage;
extern int socket_escucha_core;
extern pthread_t hilo_servidor_core;

/**
 * @brief Lee todos los campos del archivo de config del Planificador.
 */
void leer_config_planificador(t_config *config);

/**
 * @brief Se conecta contra la Placa, envía el HANDSHAKE identificándose
 * como "PLANIFICADOR" y manda un paquete de prueba serializado.
 */
void conectar_con_placa(void);

/**
 * @brief Se conecta contra el Storage, envía el HANDSHAKE identificándose
 * como "PLANIFICADOR" y manda un paquete de prueba serializado.
 */
void conectar_con_storage(void);

/**
 * @brief Crea el servidor multihilo que atiende las conexiones entrantes
 * de los distintos Cores.
 */
void *atender_cores(void *arg);

/**
 * @brief Hilo por conexión de Core: recibe el HANDSHAKE de identificación
 * y, mientras dure el Checkpoint 1, responde a los paquetes de prueba.
 */
void *atender_cliente_core(void *arg);

/**
 * @brief Libera sockets, config y logger ante SIGINT.
 */
void liberar_recursos(int signal);

#endif
