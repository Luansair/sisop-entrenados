#include "storage.h"

static void *consola_storage(void *arg)
{
	(void)arg;
	char *linea = NULL;
	size_t capacidad = 0;
	while (getline(&linea, &capacidad, stdin) != -1)
		ejecutar_comando_filesystem(linea);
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
	config_storage = iniciar_config(path_config);
	leer_config_storage(config_storage);
	logger_storage = iniciar_logger("storage.log", "STORAGE", log_level);

	log_info(logger_storage, "## Storage iniciado");

	if (!inicializar_filesystem())
	{
		log_error(logger_storage, "No se pudo inicializar el filesystem FAT32_TRAIN en <%s>", path_storage);
		return EXIT_FAILURE;
	}

	pthread_t hilo_consola;
	pthread_create(&hilo_consola, NULL, consola_storage, NULL);
	pthread_detach(hilo_consola);

	// El bind()/listen() se hacen acá, de forma sincrónica, para garantizar
	// que el servidor ya está aceptando conexiones antes de seguir.
	socket_escucha_storage = iniciar_servidor(logger_storage, puerto_escucha);

	pthread_create(&hilo_servidor_storage, NULL, atender_clientes, NULL);
	pthread_join(hilo_servidor_storage, NULL);

	return EXIT_SUCCESS;
}
