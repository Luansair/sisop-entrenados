#include "configs.h"

t_config *iniciar_config(char *archivo_config)
{
	t_config *config = config_create(archivo_config);

	if (config == NULL)
	{
		fprintf(stderr, "No se pudo abrir el archivo de configuración: %s\n", archivo_config);
		exit(EXIT_FAILURE);
	}

	return config;
}

t_log *iniciar_logger(char *path_logger, char *nombre_logger, t_log_level nivel)
{
	t_log *logger = log_create(path_logger, nombre_logger, true, nivel);

	if (logger == NULL)
	{
		fprintf(stderr, "No se pudo crear el logger: %s\n", path_logger);
		exit(EXIT_FAILURE);
	}

	return logger;
}
