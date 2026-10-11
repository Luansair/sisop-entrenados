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

	log_info(logger_planificador, "## Planificador iniciado - Job Inicial: %s", path_job_inicial);

	// el Planificador se conecta como cliente contra la Placa
	// y el Storage, se identifica con HANDSHAKE y prueba la serialización
	// con un paquete de prueba antes de levantar su propio servidor.
	conectar_con_placa();
	conectar_con_storage();
	
	// agregado fd
// ---- NUEVO: inicializar colas ----
    cola_new     = queue_create();
    cola_ready   = queue_create();
    cola_blocked = queue_create();
    cola_exit    = queue_create();

    pthread_mutex_init(&mutex_new, NULL);
    pthread_mutex_init(&mutex_ready, NULL);
    pthread_mutex_init(&mutex_blocked, NULL);
    pthread_mutex_init(&mutex_exit, NULL);

    // ---- NUEVO: coordinación Core ↔ Planificador ----
    pthread_mutex_init(&mutex_cola_cores_libres, NULL);
    cola_cores_libres = queue_create();
    sem_init(&sem_jobs_ready, 0, 0);
    sem_init(&sem_cores_libres, 0, 0);

    // ---- NUEVO: mutex del job en EXEC ----
    pthread_mutex_init(&mutex_exec, NULL);

    // ---- NUEVO: crear Job inicial (JID 0) ----
    crear_job_inicial(path_job_inicial);

    // ---- NUEVO: hilo de corto plazo ----
    pthread_t hilo_corto_plazo;
    pthread_create(&hilo_corto_plazo, NULL, planificador_corto_plazo, NULL);
    pthread_detach(hilo_corto_plazo);

	// fin agregado fd


	// Servidor multihilo para atender las conexiones entrantes de los Cores.
	// El bind()/listen() se hacen acá, de forma sincrónica, antes de crear
	// el hilo que acepta clientes.
	socket_escucha_core = iniciar_servidor(logger_planificador, puerto_escucha);
	pthread_create(&hilo_servidor_core, NULL, atender_cores, NULL);

	// TODO: crear el Job inicial (JID 0) a partir de
	// todo realizado en crear_job_inicial(path_job_inicial).
	// path_job_inicial, planificación de largo/corto plazo, syscalls, etc.

	pthread_join(hilo_servidor_core, NULL);

	return EXIT_SUCCESS;
}
