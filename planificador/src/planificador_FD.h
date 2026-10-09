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

// agregado fd
#include <semaphore.h>
#include <time.h>
#include <commons/collections/queue.h>
#include <commons/collections/dictionary.h>
// fin agregado fd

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

//agregado fd
// copia de todos los registros del Core inicializados 
// en 0 al momento de crear el Job

typedef enum { NEW, READY, EXEC, BLOCKED, EXIT } t_estado_job;

typedef struct {
    uint32_t pc;
    uint32_t p0, p1, p2, p3, p4, p5;
    uint32_t ax, bx, cx, dx;
    uint32_t e1, e2, e3;
} t_contexto_ejecucion;

typedef struct {
    uint32_t jid;
    t_estado_job estado;
    t_contexto_ejecucion contexto;
    time_t tiempo_llegada;
    time_t tiempo_inicio_exec;
    time_t tiempo_fin;
} t_pcb;


typedef enum {
    MOTIVO_QUANTUM,
    MOTIVO_EXIT,
    MOTIVO_SYSCALL_BLOQUEANTE,
    MOTIVO_PAGE_FAULT
} t_motivo_devolucion;

pcbs_por_jid = dictionary_create();
pthread_mutex_init(&mutex_pcbs_por_jid, NULL)

void planificar_largo_plazo(void);
void liberar_cupo_multiprogramacion(void);
void *planificador_corto_plazo(void *arg);
t_pcb *seleccionar_siguiente_job(void);
void lanzar_timer_quantum(t_pcb *pcb, int fd_core);
void *timer_quantum(void *arg);
void registrar_core_libre(int fd_core, const char *id_core);
void manejar_devolucion_contexto(int fd_core);
t_pcb *buscar_pcb(uint32_t jid);
void enviar_job_a_core(int fd_core, t_pcb *pcb);
void enviar_interrupcion(int fd_core, uint32_t jid, t_motivo_devolucion motivo);
void crear_job_inicial(const char *path_job_inicial);

// fin agregado fd

#endif
