#ifndef PLACA_H_
#define PLACA_H_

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

extern t_config *config_placa;
extern t_log *logger_placa;
extern t_log_level log_level;

extern char *puerto_escucha;
extern int tam_memoria;
extern int tam_pagina;
extern int retardo_memoria;
extern char *algoritmo_reemplazo;
extern char *path_instrucciones;
extern char *path_offload;
extern int tam_offload;
extern int retardo_offload;

// ------------------------------ CONEXIONES ------------------------------

extern int socket_escucha_placa;
extern pthread_t hilo_servidor_placa;

void leer_config_placa(t_config *config);
bool inicializar_memoria(void);
bool crear_job_memoria(uint32_t jid, const char *path);
bool finalizar_job_memoria(uint32_t jid);
bool asignar_memoria_job(uint32_t jid, uint32_t tamanio, uint32_t *direccion);
bool liberar_memoria_job(uint32_t jid, uint32_t direccion);
bool obtener_marco_job(uint32_t jid, uint32_t pagina, uint32_t *marco, t_resultado_memoria *resultado);
bool cargar_pagina_job(uint32_t jid, uint32_t pagina);
bool obtener_instruccion_job(uint32_t jid, uint32_t pc, char **instruccion);
bool leer_memoria_job(uint32_t jid, uint32_t direccion, uint32_t tamanio, void **contenido);
bool escribir_memoria_job(uint32_t jid, uint32_t direccion, uint32_t tamanio, const void *contenido);
void deslockear_paginas_job(uint32_t jid);
void mostrar_info_memoria(void);
void mostrar_jobs_memoria(void);
void destruir_memoria(void);

/**
 * @brief Crea el servidor multihilo que atiende las conexiones entrantes
 * del Planificador y de los distintos Cores.
 */
void *atender_clientes(void *arg);

/**
 * @brief Hilo por conexión: recibe el HANDSHAKE de identificación y,
 * mientras dure el Checkpoint 1, responde a los paquetes de prueba.
 */
void *atender_cliente(void *arg);

void liberar_recursos(int signal);

#endif
