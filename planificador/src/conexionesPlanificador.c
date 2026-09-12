#include "planificador.h"

void conectar_con_placa(void)
{
	socket_placa = crear_conexion(logger_planificador, ip_placa, puerto_placa);
	log_info(logger_planificador, "## Conectado a Placa exitosamente");

	enviar_handshake(socket_placa, "PLANIFICADOR");
	enviar_mensaje_de_prueba(logger_planificador, socket_placa, "PLANIFICADOR");
}

void conectar_con_storage(void)
{
	socket_storage = crear_conexion(logger_planificador, ip_storage, puerto_storage);
	log_info(logger_planificador, "## Conectado a Storage exitosamente");

	enviar_handshake(socket_storage, "PLANIFICADOR");
	enviar_mensaje_de_prueba(logger_planificador, socket_storage, "PLANIFICADOR");
}

void *atender_cores(void *arg)
{
	// El socket ya fue creado, bindeado y puesto en escucha de forma
	// sincrónica en main() antes de crear este hilo (ver planificador.c).
	while (1)
	{
		int *fd_conexion = malloc(sizeof(int));
		*fd_conexion = esperar_cliente(socket_escucha_core);

		if (*fd_conexion == -1)
		{
			free(fd_conexion);
			continue;
		}

		log_info(logger_planificador, "## Se conectó un nuevo Core - FD: <%d>", *fd_conexion);

		pthread_t hilo_cliente;
		pthread_create(&hilo_cliente, NULL, atender_cliente_core, fd_conexion);
		pthread_detach(hilo_cliente);
	}

	return NULL;
}

void *atender_cliente_core(void *arg)
{
	int fd_conexion = *(int *)arg;
	free(arg);

	char *identificador_core = NULL;

	while (1)
	{
		int cod_op = recibir_operacion(fd_conexion);

		switch (cod_op)
		{
		case HANDSHAKE:
			free(identificador_core);
			identificador_core = recibir_handshake(logger_planificador, fd_conexion);
			break;

		case MENSAJE_PRUEBA:
			recibir_mensaje_de_prueba(logger_planificador, fd_conexion);
			break;

		case -1:
			log_info(logger_planificador, "## Se desconectó el Core <%s> - FD: <%d>",
					 identificador_core ? identificador_core : "desconocido", fd_conexion);
			free(identificador_core);
			liberar_conexion(fd_conexion);
			pthread_exit(NULL);

		default:
			log_warning(logger_planificador, "## Operación desconocida <%d> recibida del Core", cod_op);
			break;
		}
	}
}
