#include "core.h"
#include <commons/string.h>

void conectar_con_planificador(void)
{
	socket_planificador = crear_conexion(logger_core, ip_planificador, puerto_planificador);
	log_info(logger_core, "## Conectado a Planificador exitosamente");

	char *nombre = string_from_format("CORE %s", identificador_core);
	enviar_handshake(socket_planificador, nombre);
	enviar_mensaje_de_prueba(logger_core, socket_planificador, nombre);
	free(nombre);
}

void conectar_con_placa(void)
{
	socket_placa = crear_conexion(logger_core, ip_placa, puerto_placa);
	log_info(logger_core, "## Conectado a Placa exitosamente");

	char *nombre = string_from_format("CORE %s", identificador_core);
	enviar_handshake(socket_placa, nombre);
	enviar_mensaje_de_prueba(logger_core, socket_placa, nombre);
	free(nombre);
	if (!placa_obtener_tam_pagina(socket_placa, &tam_pagina_core) || tam_pagina_core == 0)
	{
		log_error(logger_core, "No se pudo obtener el tamaño de página de la Placa");
		exit(EXIT_FAILURE);
	}
}
