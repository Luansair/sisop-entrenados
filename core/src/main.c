#include "core.h"
#include <client/core_connections.h>
#include <commons/log.h>
#include <commons/config.h>
#include <commons/string.h>
#include <stdlib.h>
#include <stdio.h>


// Stores all the pointers to resources that need to be cleaned up.
typedef struct t_resources {
    char *path_logger;
    char *nombre_logger;
    t_log *logger;
    t_config *config;
    t_connection *sched_connection;
    t_connection *placa_connection;
    t_core_client *core_client;
    t_core *core;
} t_resources;

void cleanup(
    t_resources resources) {
    if (resources.path_logger) free(resources.path_logger);
    if (resources.nombre_logger) free(resources.nombre_logger);
    if (resources.sched_connection) connection_destroy(resources.sched_connection);
    if (resources.placa_connection) connection_destroy(resources.placa_connection);
    if (resources.logger) log_destroy(resources.logger);
    if (resources.config) config_destroy(resources.config);
    if (resources.core_client) core_client_destroy(resources.core_client);
    if (resources.core) core_destroy(resources.core);
}

int main(int argc, char *argv[]) {
    if (argc < 3)
	{
		fprintf(stderr, "Uso: %s [Archivo Config] [Identificador]\n", argv[0]);
		exit(EXIT_FAILURE);
	}

    // Resources used by this function (main) to facilitate cleanup in case of errors.
    t_resources resources = {NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL};

	char *path_config = argv[1];
	char *identificador_core = argv[2];

    char *path_logger = string_from_format("core%s.log", identificador_core);
    char *nombre_logger = string_from_format("CORE_%s", identificador_core);
    resources.path_logger = path_logger;
    resources.nombre_logger = nombre_logger;

    t_config *config = config_create(path_config);
    resources.config = config;

    char *log_level_str = config_get_string_value(config, "LOG_LEVEL");
    char *sched_ip = config_get_string_value(config, "IP_PLANIFICADOR");
    char *sched_port = config_get_string_value(config, "PUERTO_PLANIFICADOR");
    char *placa_ip = config_get_string_value(config, "IP_PLACA");
    char *placa_port = config_get_string_value(config, "PUERTO_PLACA");

    t_log_level log_level;

    if (string_equals_ignore_case(log_level_str, "INFO")) {
        log_level = LOG_LEVEL_INFO;
    } else if (string_equals_ignore_case(log_level_str, "DEBUG")) {
        log_level = LOG_LEVEL_DEBUG;
    } else if (string_equals_ignore_case(log_level_str, "ERROR")) {
        log_level = LOG_LEVEL_ERROR;
    } else if (string_equals_ignore_case(log_level_str, "TRACE")) {
        log_level = LOG_LEVEL_TRACE;
    } else if (string_equals_ignore_case(log_level_str, "WARNING")) {
        log_level = LOG_LEVEL_WARNING;
    } else {
        fprintf(stderr, "Nivel de log desconocido: %s. Usando INFO por defecto.\n", log_level_str);
        log_level = LOG_LEVEL_INFO;
    }

    t_log *logger = log_create(path_logger, nombre_logger, true, log_level);
    resources.logger = logger;

    t_connection *sched_connection = core_connect_to_scheduler(sched_ip, sched_port);
    if (!sched_connection) {
        log_error(logger, "## No se pudo conectar a Planificador en %s:%s", sched_ip, sched_port);
        cleanup(resources);
        return EXIT_FAILURE;
    }
    resources.sched_connection = sched_connection;
    log_info(logger, "## Conectado a Planificador exitosamente");
    
    uint32_t page_size;
    t_connection *placa_connection = core_connect_to_placa(placa_ip, placa_port, &page_size);
    if (!placa_connection) {
        log_error(logger, "## No se pudo conectar a Placa en %s:%s", placa_ip, placa_port);
        cleanup(resources);
        return EXIT_FAILURE;
    }
    resources.placa_connection = placa_connection;
    log_info(logger, "## Conectado a Placa exitosamente");

    uint8_t core_id = (uint8_t)atoi(identificador_core);
    // Pass ownership of the connections to the core client.
    t_core_client *core_client = core_client_create(core_id, sched_connection, placa_connection);

    if (!core_client) {
        log_error(logger, "No se pudo crear el cliente del Core");
        cleanup(resources);
        return EXIT_FAILURE;
    }
    resources.core_client = core_client;
    resources.sched_connection = NULL;  // core_client now owns this connection
    resources.placa_connection = NULL;  // core_client now owns this connection
    
    // Pass ownership of core_client to the core.
    t_core *core = core_create(core_id, logger, core_client, page_size);

    if (!core) {
        log_error(logger, "No se pudo crear el Core");
        cleanup(resources);
        return EXIT_FAILURE;
    }
    resources.core = core;
    resources.core_client = NULL;  // core now owns this client

    if (core_run(core) == -1) {
        log_error(logger, "Error durante la ejecución del Core");
        cleanup(resources);
        return EXIT_FAILURE;
    }

    cleanup(resources);
    return EXIT_SUCCESS;
}