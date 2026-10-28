#include "storage.h"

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

	// TODO: formatear/leer el filesystem FAT32_TRAIN
	// y el journal si todavía no existen en PATH_STORAGE.

	// COMIENZO AGREGADO FEDE

 	inicializar_filesystem();

    pthread_t hilo_consola_t;
    pthread_create(&hilo_consola_t, NULL, hilo_consola, NULL);
    pthread_detach(hilo_consola_t);

	// FIN AGREGADO FEDE


	// El bind()/listen() se hacen acá, de forma sincrónica, para garantizar
	// que el servidor ya está aceptando conexiones antes de seguir.
	socket_escucha_storage = iniciar_servidor(logger_storage, puerto_escucha);

	pthread_create(&hilo_servidor_storage, NULL, atender_clientes, NULL);
	pthread_join(hilo_servidor_storage, NULL);

	return EXIT_SUCCESS;
}
