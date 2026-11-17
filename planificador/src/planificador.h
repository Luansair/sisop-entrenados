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

#include <semaphore.h>
#include <time.h>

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

// ------------------------------ MODELO DE JOBS ------------------------------

typedef enum { NEW, READY, EXEC, BLOCKED, EXIT } t_estado_job;

// Por cada Job del sistema se guarda su contexto de ejecución (copia de
// todos los registros del Core), su estado y timestamps para estadísticas.
typedef struct {
    uint32_t jid;
    t_estado_job estado;
    t_contexto_ejecucion contexto;
    char *path_pseudocodigo;
    time_t tiempo_llegada;
    time_t tiempo_inicio_exec;
    time_t tiempo_fin;
    double created_ms, ready_since, exec_since, estimate, burst_ms;
    double wait_ready_ms, wait_new_ms;
    uint64_t syscalls, faults, dispatches;
    uint32_t memory_current, memory_peak;
    struct t_alloc_record *allocations;
    struct t_solicitud_servicio *pending;
    int core_fd;
    const char *finish_reason;
} t_pcb;

// ------------------------------ ESTRUCTURAS DE PLANIFICACIÓN ------------------------------

// Colas de estado (NEW/READY/BLOCKED/EXIT) y de Cores libres, implementadas
// con los monitores de lista del proyecto (ver utils/monitoresListas.h):
// sacar_de_lista() bloquea automáticamente hasta que haya un elemento, por
// lo que reemplazan cola + mutex + semáforo manuales.
extern t_lista_con_semaforos *cola_new;
extern t_lista_con_semaforos *cola_ready;
extern t_lista_con_semaforos *cola_blocked;
extern t_lista_con_semaforos *cola_exit;
extern t_lista_con_semaforos *cola_cores_libres;

// Diccionario JID -> t_pcb* para búsqueda rápida (ver utils/monitoresDiccionarios.h).
extern t_diccionario_con_semaforos *pcbs_por_jid;

// Job actualmente en EXEC (lo necesita el timer de quantum para saber si,
// al vencer, el Job sigue siendo el mismo o ya se liberó por otro motivo).
extern pthread_mutex_t mutex_exec;

// Cantidad de Jobs admitidos en el sistema (NEW ya consumido), para respetar
// el grado de multiprogramación.
extern int jobs_en_sistema;
extern pthread_mutex_t mutex_multiprogramacion;

void planificar_largo_plazo(void);
void liberar_cupo_multiprogramacion(void);
bool crear_job_inicial(const char *path_job_inicial);
void finalizar_job(t_pcb *pcb);
void destruir_pcb(void *elemento);
t_pcb *buscar_pcb(uint32_t jid);

void *planificador_corto_plazo(void *arg);
void lanzar_timer_quantum(uint32_t jid, int fd_core);
void *timer_quantum(void *arg);

void registrar_core_libre(int fd_core, const char *id_core);
void manejar_devolucion_contexto(int fd_core);
void enviar_job_a_core(int fd_core, t_pcb *pcb);

// ------------------------------ SERVICIOS (Checkpoint 3) ------------------------------

// Una solicitud de Servicio en espera: lo que llegó en la syscall, listo
// para que el hilo del Servicio correspondiente la procese en FIFO.
typedef struct t_solicitud_servicio {
    uint32_t jid;
    char *nombre_archivo;      // sólo para Loader (LOAD_BATCH); "" para los demás.
    t_rango_fisico *rangos;    // [DireccionFisica;Tamaño] por cada página involucrada.
    int cant_rangos;
    uint32_t size;
    t_tipo_syscall type;
} t_solicitud_servicio;

// Una cola FIFO por Servicio: cada uno atiende una única solicitud a la vez.
extern t_lista_con_semaforos *cola_loader;
extern t_lista_con_semaforos *cola_labeler;
extern t_lista_con_semaforos *cola_logger;

// Archivo de reportes del Logger (distinto del log del módulo).
extern FILE *archivo_reportes;
extern pthread_mutex_t mutex_archivo_reportes;

// Los 3 Servicios comparten la única conexión a la Placa (socket_placa):
// este mutex serializa cada round-trip de pedido/respuesta para que no se
// intercalen los bytes de dos operaciones concurrentes en el socket.
extern pthread_mutex_t mutex_socket_placa;

void manejar_solicitud_syscall(int fd_core);
void destruir_solicitud_servicio(t_solicitud_servicio *solicitud);
void finalizar_servicio(t_solicitud_servicio *solicitud, const char *nombre_servicio);
const char *nombre_syscall_a_string(t_tipo_syscall tipo);

void *hilo_loader(void *arg);
void *hilo_labeler(void *arg);
void *hilo_logger(void *arg);

typedef struct t_core_slot {
    int fd;
    bool connected, queued;
    t_pcb *pcb;
    uint64_t generation;
    struct t_core_slot *next;
} t_core_slot;
extern t_core_slot *cores;
extern pthread_mutex_t mutex_socket_storage;
extern t_lista_con_semaforos *cola_checkpoint;
double ahora_ms(void);
void poner_ready(t_pcb *pcb);
void iniciar_core(int fd);
void desconectar_core(int fd);
void despachar_pendiente(t_pcb *pcb);
void *hilo_checkpoint(void *arg);
void responder_syscall(int fd, bool ok, uint32_t value);
void registrar_asignacion(t_pcb *pcb, uint32_t address, uint32_t size);
void registrar_liberacion(t_pcb *pcb, uint32_t address);
void fallar_servicio(t_solicitud_servicio *solicitud, const char *mensaje);
#endif
