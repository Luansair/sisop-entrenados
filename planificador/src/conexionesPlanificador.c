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
		
		// agregado fd
		case SOLICITUD_JOB:
            registrar_core_libre(fd_conexion, identificador_core);
            break;

        case DEVOLUCION_CONTEXTO:
            manejar_devolucion_contexto(fd_conexion);
            break;
		//fin agregado fd

		default:
			log_warning(logger_planificador, "## Operación desconocida <%d> recibida del Core", cod_op);
			break;
		}
	}

	// agregado fd

void registrar_core_libre(int fd_core, const char *id_core)
{
    log_info(logger_planificador,
             "## Core <%s> disponible - FD: <%d>", id_core, fd_core);

    pthread_mutex_lock(&mutex_cola_cores_libres);
    int *fd_ptr = malloc(sizeof(int));
    *fd_ptr = fd_core;
    queue_push(cola_cores_libres, fd_ptr);
    pthread_mutex_unlock(&mutex_cola_cores_libres);

    sem_post(&sem_cores_libres);
}

void enviar_job_a_core(int fd_core, t_pcb *pcb)
{
    // Serializar JID + contexto y enviar con el opcode correspondiente
    t_paquete *paquete = crear_paquete(ENVIAR_JOB);
    
    agregar_a_paquete(paquete, &pcb->jid, sizeof(uint32_t));
	// si estan mandando una estructura entera, hay error por padding
    agregar_a_paquete(paquete, &pcb->contexto, sizeof(t_contexto_ejecucion));
    enviar_paquete(paquete, fd_core);
    eliminar_paquete(paquete);
}

void enviar_interrupcion(int fd_core, uint32_t jid, t_motivo_devolucion motivo)
{
    t_paquete *paquete = crear_paquete(INTERRUPCION);
    agregar_a_paquete(paquete, &jid, sizeof(uint32_t)); // esta ok
    // No hay paddin, ya que es un numero.
    agregar_a_paquete(paquete, &motivo, sizeof(t_motivo_devolucion));
    enviar_paquete(paquete, fd_core);
    eliminar_paquete(paquete);
}

	// fin agregado fd

	// comienzo agregado fd
void manejar_devolucion_contexto(int fd_core)
{
    uint32_t jid;
    t_contexto_ejecucion ctx;
    t_motivo_devolucion motivo;

    recibir_contexto(fd_core, &jid, &ctx, &motivo);

    t_pcb *pcb = buscar_pcb(jid);
    if (pcb == NULL) return;

    pcb->contexto = ctx;

    pthread_mutex_lock(&mutex_exec);
    job_en_exec_actual = NULL;
	    pthread_mutex_unlock(&mutex_exec);

    registrar_core_libre(fd_core, "?");

    switch (motivo)
    {
    case MOTIVO_QUANTUM:
        pcb->estado = READY;
        pthread_mutex_lock(&mutex_ready);
        queue_push(cola_ready, pcb);
        pthread_mutex_unlock(&mutex_ready);

        log_info(logger_planificador,
                 "## (%u) Pasa del estado EXEC al estado READY", jid);

        sem_post(&sem_jobs_ready);
        break;

    case MOTIVO_EXIT:
        pcb->estado = EXIT;
        pcb->tiempo_fin = time(NULL);

        pthread_mutex_lock(&mutex_exit);
        queue_push(cola_exit, pcb);
		        pthread_mutex_unlock(&mutex_exit);

        log_info(logger_planificador,
                 "## (%u) Pasa del estado EXEC al estado EXIT", jid);

        log_info(logger_planificador,
                 "## (%u) finalizó su ejecución con motivo de EXIT. "
                 "Estadísticas: ...", jid);

        liberar_cupo_multiprogramacion();
        break;

    case MOTIVO_SYSCALL_BLOQUEANTE:
        pcb->estado = BLOCKED;
        pthread_mutex_lock(&mutex_blocked);
        queue_push(cola_blocked, pcb);
        pthread_mutex_unlock(&mutex_blocked);

        log_info(logger_planificador,
                 "## (%u) Pasa del estado EXEC al estado BLOCKED", jid);

        liberar_cupo_multiprogramacion();
        break;
	    case MOTIVO_PAGE_FAULT:
        // Check 3
        pcb->estado = BLOCKED;
        pthread_mutex_lock(&mutex_blocked);
        queue_push(cola_blocked, pcb);
        pthread_mutex_unlock(&mutex_blocked);

        log_info(logger_planificador,
                 "## (%u) Pasa del estado EXEC al estado BLOCKED", jid);

        liberar_cupo_multiprogramacion();
        break;
    }
}

	// fin agregado fd
	
}
