#include "core.h"

t_config *config_core;
t_log *logger_core;
t_log_level log_level;

char *identificador_core;

char *ip_planificador;
char *puerto_planificador;
char *ip_placa;
char *puerto_placa;
uint32_t tam_pagina_core;

int socket_planificador = -1;
int socket_placa = -1;

void leer_config_core(t_config *config)
{
	log_level = log_level_from_string(config_get_string_value(config, "LOG_LEVEL"));
	ip_planificador = config_get_string_value(config, "IP_PLANIFICADOR");
	puerto_planificador = config_get_string_value(config, "PUERTO_PLANIFICADOR");
	ip_placa = config_get_string_value(config, "IP_PLACA");
	puerto_placa = config_get_string_value(config, "PUERTO_PLACA");
}

void liberar_recursos(int signal)
{
	if (signal != SIGINT)
		return;

	log_info(logger_core, "## Apagando Core <%s>", identificador_core);

	liberar_conexion(socket_planificador);
	liberar_conexion(socket_placa);

	config_destroy(config_core);
	log_destroy(logger_core);

	exit(EXIT_SUCCESS);
}
