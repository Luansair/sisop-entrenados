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

		case SOLICITUD_JOB:
			registrar_core_libre(fd_conexion, identificador_core);
			break;

		case DEVOLUCION_CONTEXTO:
			manejar_devolucion_contexto(fd_conexion);
			break;

		case SOLICITUD_SYSCALL:
			manejar_solicitud_syscall(fd_conexion);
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

	return NULL;
}

void registrar_core_libre(int fd_core, const char *id_core)
{
	log_info(logger_planificador, "## Core <%s> disponible - FD: <%d>", id_core, fd_core);

	int *fd_ptr = malloc(sizeof(int));
	*fd_ptr = fd_core;
	agregar_a_lista(cola_cores_libres, fd_ptr);
}

void enviar_job_a_core(int fd_core, t_pcb *pcb)
{
	enviar_job(fd_core, pcb->jid, &pcb->contexto, pcb->path_pseudocodigo);
}

void manejar_devolucion_contexto(int fd_core)
{
	uint32_t jid;
	uint32_t pagina;
	t_contexto_ejecucion contexto;
	t_motivo_devolucion motivo;

	recibir_devolucion_contexto_con_pagina(fd_core, &jid, &contexto, &motivo, &pagina);

	t_pcb *pcb = buscar_pcb(jid);
	if (pcb == NULL)
		return;

	pcb->contexto = contexto;

	pthread_mutex_lock(&mutex_exec);
	if (job_en_exec_actual == pcb)
		job_en_exec_actual = NULL;
	pthread_mutex_unlock(&mutex_exec);

	registrar_core_libre(fd_core, "?");

	switch (motivo)
	{
	case MOTIVO_QUANTUM:
		pcb->estado = READY;
		agregar_a_lista(cola_ready, pcb);

		log_info(logger_planificador,
				 "## (%u) Pasa del estado EXEC al estado READY", jid);
		break;

	case MOTIVO_EXIT:
		finalizar_job(pcb);
		break;

	case MOTIVO_SYSCALL_BLOQUEANTE:
	case MOTIVO_PAGE_FAULT:
		// La syscall bloqueante llega por separado como SOLICITUD_SYSCALL.
		pcb->estado = BLOCKED;
		agregar_a_lista(cola_blocked, pcb);

		log_info(logger_planificador,
				 "## (%u) Pasa del estado EXEC al estado BLOCKED", jid);
		if (motivo == MOTIVO_PAGE_FAULT)
		{
			pthread_mutex_lock(&mutex_socket_placa);
			bool cargada = placa_cargar_pagina(socket_placa, jid, pagina);
			pthread_mutex_unlock(&mutex_socket_placa);
			if (!cargada)
			{
				log_error(logger_planificador, "## (%u) No se pudo cargar la página %u", jid, pagina);
				sacar_elemento_de_lista(cola_blocked, pcb);
				finalizar_job(pcb);
				break;
			}
			sacar_elemento_de_lista(cola_blocked, pcb);
			pcb->estado = READY;
			agregar_a_lista(cola_ready, pcb);
			log_info(logger_planificador, "## (%u) Pasa del estado BLOCKED al estado READY", jid);
		}
		// El Job sigue "en el sistema" mientras está bloqueado: no se
		// libera cupo de multiprogramación acá, eso es sólo para EXIT.
		break;
	}
}
