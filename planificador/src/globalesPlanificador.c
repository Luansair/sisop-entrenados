#include "planificador.h"

t_config *config_planificador;
t_log *logger_planificador;
t_log_level log_level;

char *puerto_escucha;
char *ip_placa;
char *puerto_placa;
char *ip_storage;
char *puerto_storage;

char *algoritmo_planificacion;
int rr_quantum;
int estimacion_inicial;
double hrrn_alfa;
int grado_multiprogramacion;
char *path_datos;
int retardo_loader;
char *path_reportes;

int socket_placa = -1;
int socket_storage = -1;
int socket_escucha_core = -1;
pthread_t hilo_servidor_core;

// agregado fd
// ---- NUEVO: Colas de estado ----
t_queue *cola_new;
t_queue *cola_ready;
t_queue *cola_blocked;
t_queue *cola_exit;

pthread_mutex_t mutex_new;
pthread_mutex_t mutex_ready;
pthread_mutex_t mutex_blocked;
pthread_mutex_t mutex_exit;

// ---- NUEVO: Coordinación Core ↔ Planificador ----
pthread_mutex_t mutex_cola_cores_libres;
t_queue *cola_cores_libres;

sem_t sem_jobs_ready;
sem_t sem_cores_libres;

// ---- NUEVO: Contador de grado de multiprogramación ----
int jobs_en_sistema = 0;

// ---- NUEVO: Job actualmente en EXEC (para el timer del quantum) ----
t_pcb *job_en_exec_actual = NULL;
pthread_mutex_t mutex_exec;

// ---- NUEVO: diccionario para búsqueda rápida por JID ----
t_dictionary *pcbs_por_jid;
pthread_mutex_t mutex_pcbs_por_jid;

// fin agregado fd

void leer_config_planificador(t_config *config)
{
	puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
	ip_placa = config_get_string_value(config, "IP_PLACA");
	puerto_placa = config_get_string_value(config, "PUERTO_PLACA");
	ip_storage = config_get_string_value(config, "IP_STORAGE");
	puerto_storage = config_get_string_value(config, "PUERTO_STORAGE");
	log_level = log_level_from_string(config_get_string_value(config, "LOG_LEVEL"));

	// Se leen desde ya (van a hacer falta en los próximos checkpoints), aunque
	// todavía no se usen en el Checkpoint 1 (Conexiones y Serialización).
	algoritmo_planificacion = config_get_string_value(config, "ALGORITMO_PLANIFICACION");
	rr_quantum = config_get_int_value(config, "RR_QUANTUM");
	estimacion_inicial = config_get_int_value(config, "ESTIMACION_INICIAL");
	hrrn_alfa = config_get_double_value(config, "HRRN_ALFA");
	grado_multiprogramacion = config_get_int_value(config, "GRADO_MULTIPROGRAMACION");
	path_datos = config_get_string_value(config, "PATH_DATOS");
	retardo_loader = config_get_int_value(config, "RETARDO_LOADER");
	path_reportes = config_get_string_value(config, "PATH_REPORTES");
}

void liberar_recursos(int signal)
{
	if (signal != SIGINT)
		return;

	log_info(logger_planificador, "## Apagando Planificador");

	liberar_conexion(socket_placa);
	liberar_conexion(socket_storage);
	liberar_conexion(socket_escucha_core);

	// --- Diccionario de PCBs ---
    pthread_mutex_lock(&mutex_pcbs_por_jid);
    dictionary_destroy_and_destroy_elements(pcbs_por_jid, free);
    pthread_mutex_unlock(&mutex_pcbs_por_jid);
	// --- Colas ---
    queue_destroy(cola_new);
    queue_destroy(cola_ready);
    queue_destroy(cola_blocked);
    queue_destroy(cola_exit);
    queue_destroy(cola_cores_libres);

    // --- Mutex ---
    pthread_mutex_destroy(&mutex_new);
    pthread_mutex_destroy(&mutex_ready);
    pthread_mutex_destroy(&mutex_blocked);
    pthread_mutex_destroy(&mutex_exit);
    pthread_mutex_destroy(&mutex_cola_cores_libres);
    pthread_mutex_destroy(&mutex_exec);
    pthread_mutex_destroy(&mutex_pcbs_por_jid);

    // --- Semáforos ---
    sem_destroy(&sem_jobs_ready);
    sem_destroy(&sem_cores_libres);

    // --- Config y logger ---
    config_destroy(config_planificador);
    log_destroy(logger_planificador);

	exit(EXIT_SUCCESS);
}
