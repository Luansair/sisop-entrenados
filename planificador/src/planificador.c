#include "planificador.h"

int main(int argc, char *argv[])
{
	signal(SIGINT, liberar_recursos);

	if (argc < 3)
	{
		fprintf(stderr, "Uso: %s [Archivo Config] [Path Job Inicial]\n", argv[0]);
		exit(EXIT_FAILURE);
	}

	char *path_config = argv[1];
	char *path_job_inicial = argv[2];

	// INICIO CONFIG Y LOGGER
	config_planificador = iniciar_config(path_config);
	leer_config_planificador(config_planificador);
	logger_planificador = iniciar_logger("planificador.log", "PLANIFICADOR", log_level);
    if (grado_multiprogramacion <= 0 || rr_quantum <= 0 || estimacion_inicial <= 0 ||
        hrrn_alfa < 0 || hrrn_alfa > 1 ||
        (strcmp(algoritmo_planificacion, "FIFO") && strcmp(algoritmo_planificacion, "RR") && strcmp(algoritmo_planificacion, "HRRN"))) {
        log_error(logger_planificador, "Configuracion de planificacion invalida"); return EXIT_FAILURE;
    }

	log_info(logger_planificador, "## Planificador iniciado - Job Inicial: %s", path_job_inicial);

	// el Planificador se conecta como cliente contra la Placa
	// y el Storage, se identifica con HANDSHAKE y prueba la serialización
	// con un paquete de prueba antes de levantar su propio servidor.
	conectar_con_placa();
	conectar_con_storage();

	// ---- Estructuras de planificación ----
	cola_new          = crear_lista_con_semaforos();
	cola_ready        = crear_lista_con_semaforos();
	cola_blocked      = crear_lista_con_semaforos();
	cola_exit         = crear_lista_con_semaforos();
	cola_cores_libres = crear_lista_con_semaforos();

	pcbs_por_jid = crear_diccionario_con_semaforos();

	pthread_mutexattr_t recursive;
    pthread_mutexattr_init(&recursive);
    pthread_mutexattr_settype(&recursive, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&mutex_exec, &recursive);
    pthread_mutexattr_destroy(&recursive);
	pthread_mutex_init(&mutex_multiprogramacion, NULL);

	// ---- Servicios (Loader/Labeler/Logger) ----
	cola_loader  = crear_lista_con_semaforos();
	cola_labeler = crear_lista_con_semaforos();
	cola_logger  = crear_lista_con_semaforos();
    cola_checkpoint = crear_lista_con_semaforos();
	pthread_mutex_init(&mutex_archivo_reportes, NULL);
	pthread_mutex_init(&mutex_socket_placa, NULL);
    pthread_mutex_init(&mutex_socket_storage, NULL);

	archivo_reportes = fopen(path_reportes, "a");
	if (archivo_reportes == NULL)
	{
		log_error(logger_planificador, "## No se pudo abrir el archivo de reportes <%s>", path_reportes);
		exit(EXIT_FAILURE);
	}

	// ---- Job inicial (JID 0) ----
	if (!crear_job_inicial(path_job_inicial)) { log_error(logger_planificador, "No se pudo crear el Job inicial"); return EXIT_FAILURE; }

	// ---- Hilo de planificación de corto plazo ----
	pthread_t hilo_corto_plazo;
	pthread_create(&hilo_corto_plazo, NULL, planificador_corto_plazo, NULL);
	pthread_detach(hilo_corto_plazo);

	// ---- Hilos de Servicios (uno por Servicio: atienden una solicitud a la vez) ----
	pthread_t hilo_loader_th, hilo_labeler_th, hilo_logger_th;
	pthread_create(&hilo_loader_th, NULL, hilo_loader, NULL);
	pthread_create(&hilo_labeler_th, NULL, hilo_labeler, NULL);
	pthread_create(&hilo_logger_th, NULL, hilo_logger, NULL);
	pthread_detach(hilo_loader_th);
	pthread_detach(hilo_labeler_th);
	pthread_detach(hilo_logger_th);
    pthread_t checkpoint_thread;
    pthread_create(&checkpoint_thread, NULL, hilo_checkpoint, NULL);
    pthread_detach(checkpoint_thread);

	// Servidor multihilo para atender las conexiones entrantes de los Cores.
	// El bind()/listen() se hacen acá, de forma sincrónica, antes de crear
	// el hilo que acepta clientes.
	socket_escucha_core = iniciar_servidor(logger_planificador, puerto_escucha);
	pthread_create(&hilo_servidor_core, NULL, atender_cores, NULL);

	pthread_join(hilo_servidor_core, NULL);

	return EXIT_SUCCESS;
}
