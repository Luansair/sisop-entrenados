#include "placa.h"

t_config *config_placa;
t_log *logger_placa;
t_log_level log_level;

char *puerto_escucha;
int tam_memoria;
int tam_pagina;
int retardo_memoria;
char *algoritmo_reemplazo;
char *path_instrucciones;
char *path_offload;
int tam_offload;
int retardo_offload;

int socket_escucha_placa = -1;
pthread_t hilo_servidor_placa;

void leer_config_placa(t_config *config)
{
	puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
	log_level = log_level_from_string(config_get_string_value(config, "LOG_LEVEL"));
	tam_memoria = config_get_int_value(config, "TAM_MEMORIA");
	tam_pagina = config_get_int_value(config, "TAM_PAGINA");
	retardo_memoria = config_get_int_value(config, "RETARDO_MEMORIA");
	algoritmo_reemplazo = config_get_string_value(config, "ALGORITMO_REEMPLAZO");
	path_instrucciones = config_get_string_value(config, "PATH_INSTRUCCIONES");
	path_offload = config_get_string_value(config, "PATH_OFFLOAD");
	tam_offload = config_get_int_value(config, "TAM_OFFLOAD");
	retardo_offload = config_get_int_value(config, "RETARDO_OFFLOAD");
}

void liberar_recursos(int signal)
{
	if (signal != SIGINT)
		return;

	log_info(logger_placa, "## Apagando Placa");

	liberar_conexion(socket_escucha_placa);
	destruir_memoria();

	config_destroy(config_placa);
	log_destroy(logger_placa);

	exit(EXIT_SUCCESS);
}
