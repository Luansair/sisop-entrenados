#include "placa.h"

static void *consola_placa(void *arg)
{
	(void)arg;
	char *linea = NULL;
	size_t capacidad = 0;
	while (getline(&linea, &capacidad, stdin) != -1)
	{
		if (strncmp(linea, "INFO", 4) == 0)
			mostrar_info_memoria();
		else if (strncmp(linea, "TLS", 3) == 0)
			mostrar_jobs_memoria();
	}
	free(linea);
	return NULL;
}

int main(int argc, char *argv[])
{
	signal(SIGINT, liberar_recursos);

	if (argc < 2)
	{
		fprintf(stderr, "Uso: %s [Archivo Config]\n", argv[0]);
		exit(EXIT_FAILURE);
	}

	char *path_config = argv[1];

	// INICIO CONFIG Y LOGGER
	config_placa = iniciar_config(path_config);
	leer_config_placa(config_placa);
	logger_placa = iniciar_logger("placa.log", "PLACA", log_level);

	log_info(logger_placa, "## Placa iniciada");

	if (!inicializar_memoria())
	{
		log_error(logger_placa, "No se pudo inicializar la memoria u Offload");
		return EXIT_FAILURE;
	}

	pthread_t hilo_consola;
	pthread_create(&hilo_consola, NULL, consola_placa, NULL);
	pthread_detach(hilo_consola);

	// El bind()/listen() se hacen acá, de forma sincrónica, para garantizar
	// que el servidor ya está aceptando conexiones antes de seguir.
	socket_escucha_placa = iniciar_servidor(logger_placa, puerto_escucha);

	pthread_create(&hilo_servidor_placa, NULL, atender_clientes, NULL);
	pthread_join(hilo_servidor_placa, NULL);

	return EXIT_SUCCESS;
}
