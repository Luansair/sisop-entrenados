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

// ------------------------------ PLANIFICACIÓN (Checkpoint 2) ------------------------------

// Colas de estado y de Cores libres (ver monitoresListas.h: ya incluyen su
// propio mutex y semáforo de cantidad de elementos).
t_lista_con_semaforos *cola_new;
t_lista_con_semaforos *cola_ready;
t_lista_con_semaforos *cola_blocked;
t_lista_con_semaforos *cola_exit;
t_lista_con_semaforos *cola_cores_libres;

// Diccionario JID -> t_pcb* (ver monitoresDiccionarios.h).
t_diccionario_con_semaforos *pcbs_por_jid;

// Job actualmente en EXEC (para el timer del quantum).
pthread_mutex_t mutex_exec;

// Cantidad de Jobs admitidos en el sistema, para respetar el grado de multiprogramación.
int jobs_en_sistema = 0;
pthread_mutex_t mutex_multiprogramacion;

// ------------------------------ SERVICIOS (Checkpoint 3) ------------------------------

t_lista_con_semaforos *cola_loader;
t_lista_con_semaforos *cola_labeler;
t_lista_con_semaforos *cola_logger;

FILE *archivo_reportes;
pthread_mutex_t mutex_archivo_reportes;
pthread_mutex_t mutex_socket_placa;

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

	// --- Diccionario de PCBs (dueño de la memoria de cada t_pcb) ---
    destruir_diccionario(pcbs_por_jid, destruir_pcb);

	// --- Colas de estado (sólo contienen punteros ya liberados arriba) ---
    destruir_lista_con_semaforos(cola_new);
    destruir_lista_con_semaforos(cola_ready);
    destruir_lista_con_semaforos(cola_blocked);
    destruir_lista_con_semaforos(cola_exit);
    destruir_lista_con_semaforos(cola_cores_libres);

    // --- Colas de Servicios ---
    destruir_lista_con_semaforos(cola_loader);
    destruir_lista_con_semaforos(cola_labeler);
    destruir_lista_con_semaforos(cola_logger);
    destruir_lista_con_semaforos(cola_checkpoint);

    // --- Mutex propios ---
    pthread_mutex_destroy(&mutex_exec);
    pthread_mutex_destroy(&mutex_multiprogramacion);
    pthread_mutex_destroy(&mutex_archivo_reportes);
    pthread_mutex_destroy(&mutex_socket_placa);
    pthread_mutex_destroy(&mutex_socket_storage);

    // --- Archivo de reportes ---
    if (archivo_reportes != NULL)
        fclose(archivo_reportes);

    // --- Config y logger ---
    config_destroy(config_planificador);
    log_destroy(logger_planificador);

	exit(EXIT_SUCCESS);
}
