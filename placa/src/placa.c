#include "placa.h"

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

	// TODO: inicializar memoria de datos, tablas de
	// páginas, offload/swap, etc.

	// El bind()/listen() se hacen acá, de forma sincrónica, para garantizar
	// que el servidor ya está aceptando conexiones antes de seguir.
	socket_escucha_placa = iniciar_servidor(logger_placa, puerto_escucha);

	pthread_create(&hilo_servidor_placa, NULL, atender_clientes, NULL);
	pthread_join(hilo_servidor_placa, NULL);

	return EXIT_SUCCESS;
}
