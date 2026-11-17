#include "placa.h"

static void responder_memoria(int fd, t_resultado_memoria resultado, uint32_t valor)
{
	t_paquete *paquete = crear_paquete(RESPUESTA_MEMORIA);
	cargar_int_a_paquete(paquete, (int)resultado);
	cargar_uint32_a_paquete(paquete, valor);
	enviar_paquete(paquete, fd);
	eliminar_paquete(paquete);
}

static void responder_instruccion(int fd, bool ok, const char *linea)
{
	t_paquete *paquete = crear_paquete(INSTRUCCION);
	cargar_int_a_paquete(paquete, ok ? RESULTADO_OK : RESULTADO_ERROR);
	cargar_string_a_paquete(paquete, (char *)(linea ? linea : ""));
	enviar_paquete(paquete, fd);
	eliminar_paquete(paquete);
}

void *atender_clientes(void *arg)
{
	// El socket ya fue creado, bindeado y puesto en escucha de forma
	// sincrónica en main() antes de crear este hilo (ver placa.c).
	while (1)
	{
		int *fd_conexion = malloc(sizeof(int));
		*fd_conexion = esperar_cliente(socket_escucha_placa);

		if (*fd_conexion == -1)
		{
			free(fd_conexion);
			continue;
		}

		log_info(logger_placa, "## Cliente conectado - FD del socket: <%d>", *fd_conexion);

		pthread_t hilo_cliente;
		pthread_create(&hilo_cliente, NULL, atender_cliente, fd_conexion);
		pthread_detach(hilo_cliente);
	}

	return NULL;
}

void *atender_cliente(void *arg)
{
	int fd_conexion = *(int *)arg;
	free(arg);

	char *identificador_cliente = NULL;

	while (1)
	{
		int cod_op = recibir_operacion(fd_conexion);

		switch (cod_op)
		{
		case OBTENER_TAM_PAGINA:
			responder_memoria(fd_conexion, RESULTADO_OK, (uint32_t)tam_pagina);
			break;

		case HANDSHAKE:
			free(identificador_cliente);
			identificador_cliente = recibir_handshake(logger_placa, fd_conexion);
			break;

		case MENSAJE_PRUEBA:
			recibir_mensaje_de_prueba(logger_placa, fd_conexion);
			break;

		case CREAR_JOB:
		{
			t_buffer *buffer = recibir_paquete(fd_conexion);
			uint32_t jid = recibir_uint32_de_buffer(buffer);
			char *path = recibir_string_de_buffer(buffer);
			limpiar_buffer(buffer);
			bool ok = path && crear_job_memoria(jid, path);
			free(path);
			responder_memoria(fd_conexion, ok ? RESULTADO_OK : RESULTADO_ERROR, 0);
			break;
		}

		case FINALIZAR_JOB:
		{
			t_buffer *buffer = recibir_paquete(fd_conexion);
			uint32_t jid = recibir_uint32_de_buffer(buffer);
			limpiar_buffer(buffer);
			responder_memoria(fd_conexion, finalizar_job_memoria(jid) ? RESULTADO_OK : RESULTADO_ERROR, 0);
			break;
		}

		case ASIGNAR_MEMORIA:
		{
			t_buffer *buffer = recibir_paquete(fd_conexion);
			uint32_t jid = recibir_uint32_de_buffer(buffer);
			uint32_t tamanio = recibir_uint32_de_buffer(buffer);
			limpiar_buffer(buffer);
			uint32_t direccion = 0;
			bool ok = asignar_memoria_job(jid, tamanio, &direccion);
			responder_memoria(fd_conexion, ok ? RESULTADO_OK : RESULTADO_ERROR, direccion);
			break;
		}

		case LIBERAR_MEMORIA:
		{
			t_buffer *buffer = recibir_paquete(fd_conexion);
			uint32_t jid = recibir_uint32_de_buffer(buffer);
			uint32_t direccion = recibir_uint32_de_buffer(buffer);
			limpiar_buffer(buffer);
			responder_memoria(fd_conexion, liberar_memoria_job(jid, direccion) ? RESULTADO_OK : RESULTADO_ERROR, 0);
			break;
		}

		case OBTENER_MARCO:
		{
			t_buffer *buffer = recibir_paquete(fd_conexion);
			uint32_t jid = recibir_uint32_de_buffer(buffer);
			uint32_t pagina = recibir_uint32_de_buffer(buffer);
			limpiar_buffer(buffer);
			uint32_t marco = 0;
			t_resultado_memoria resultado;
			obtener_marco_job(jid, pagina, &marco, &resultado);
			responder_memoria(fd_conexion, resultado, marco);
			break;
		}

		case CARGAR_PAGINA:
		{
			t_buffer *buffer = recibir_paquete(fd_conexion);
			uint32_t jid = recibir_uint32_de_buffer(buffer);
			uint32_t pagina = recibir_uint32_de_buffer(buffer);
			limpiar_buffer(buffer);
			bool ok = cargar_pagina_job(jid, pagina);
			responder_memoria(fd_conexion, ok ? RESULTADO_OK : RESULTADO_ERROR, 0);
			break;
		}

		case SOLICITUD_INSTRUCCION:
		{
			t_buffer *buffer = recibir_paquete(fd_conexion);
			uint32_t jid = recibir_uint32_de_buffer(buffer);
			uint32_t pc = recibir_uint32_de_buffer(buffer);
			limpiar_buffer(buffer);
			char *linea = NULL;
			bool ok = obtener_instruccion_job(jid, pc, &linea);
			responder_instruccion(fd_conexion, ok, linea);
			free(linea);
			break;
		}

		case LEER_DATOS:
		{
			uint32_t jid, direccion, tamanio;
			recibir_pedido_lectura(fd_conexion, &jid, &direccion, &tamanio);
			void *contenido = NULL;
			if (leer_memoria_job(jid, direccion, tamanio, &contenido))
			{
				enviar_datos_leidos(fd_conexion, contenido, (int)tamanio);
				free(contenido);
			}
			else
				enviar_op_code(fd_conexion, ERROR);
			break;
		}

		case ESCRIBIR_DATOS:
		{
			uint32_t jid, direccion, tamanio;
			void *contenido = NULL;
			recibir_pedido_escritura(fd_conexion, &jid, &direccion, &tamanio, &contenido);
			bool ok = escribir_memoria_job(jid, direccion, tamanio, contenido);
			free(contenido);
			if (ok) enviar_ok(fd_conexion);
			else enviar_op_code(fd_conexion, ERROR);
			break;
		}

		case DESLOCKEO_PAGINAS:
		{
			t_buffer *buffer = recibir_paquete(fd_conexion);
			uint32_t jid = recibir_uint32_de_buffer(buffer);
			limpiar_buffer(buffer);
			deslockear_paginas_job(jid);
			responder_memoria(fd_conexion, RESULTADO_OK, 0);
			break;
		}

		case -1:
			log_info(logger_placa, "## Se desconectó <%s> - FD: <%d>",
					 identificador_cliente ? identificador_cliente : "desconocido", fd_conexion);
			free(identificador_cliente);
			liberar_conexion(fd_conexion);
			pthread_exit(NULL);

		default:
			log_warning(logger_placa, "## Operación desconocida <%d> recibida", cod_op);
			break;
		}
	}
}
