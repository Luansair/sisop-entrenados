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
    iniciar_core(fd_conexion);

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
            desconectar_core(fd_conexion);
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

void enviar_job_a_core(int fd, t_pcb *p) { enviar_job(fd, p->jid, &p->contexto, p->path_pseudocodigo); }
void manejar_devolucion_contexto(int fd) {
    uint32_t jid, page; t_contexto_ejecucion ctx; t_motivo_devolucion reason;
    recibir_devolucion_contexto_con_pagina(fd, &jid, &ctx, &reason, &page);
    pthread_mutex_lock(&mutex_exec);
    t_pcb *p = buscar_pcb(jid);
    if (!p || p->estado != EXEC || p->core_fd != fd) { pthread_mutex_unlock(&mutex_exec); return; }
    p->contexto = ctx; p->burst_ms += ahora_ms() - p->exec_since;
    for (t_core_slot *c = cores; c; c = c->next) if (c->connected && c->fd == fd) { c->pcb = NULL; c->generation++; break; }
    p->core_fd = -1;
    if (reason == MOTIVO_EXIT || reason == MOTIVO_ERROR) {
        log_info(logger_planificador, "## (%u) - Solicitó syscall: %s", jid, reason == MOTIVO_EXIT ? "EXIT" : "ERROR");
        if (reason == MOTIVO_EXIT) p->syscalls++;
        p->finish_reason = reason == MOTIVO_ERROR ? "ERROR" : "EXIT"; finalizar_job(p);
    } else if (reason == MOTIVO_QUANTUM) {
        poner_ready(p); log_info(logger_planificador, "## (%u) Pasa del estado EXEC al estado READY", jid);
    } else {
        p->estimate = hrrn_alfa * p->burst_ms + (1 - hrrn_alfa) * p->estimate;
        if (p->estimate < 1) p->estimate = 1;
        p->burst_ms = 0; p->estado = BLOCKED;
        agregar_a_lista(cola_blocked, p);
        log_info(logger_planificador, "## (%u) Pasa del estado EXEC al estado BLOCKED", jid);
        if (reason == MOTIVO_PAGE_FAULT) {
            p->faults++;
            pthread_mutex_unlock(&mutex_exec);
            pthread_mutex_lock(&mutex_socket_placa);
            bool loaded = placa_cargar_pagina(socket_placa, jid, page);
            pthread_mutex_unlock(&mutex_socket_placa);
            pthread_mutex_lock(&mutex_exec);
            sacar_elemento_de_lista(cola_blocked, p);
            if (loaded) { poner_ready(p); log_info(logger_planificador, "## (%u) Pasa del estado BLOCKED al estado READY", jid); }
            else { p->finish_reason = "ERROR_PAGE_FAULT"; finalizar_job(p); }
        } else despachar_pendiente(p);
    }
    pthread_mutex_unlock(&mutex_exec);
}
