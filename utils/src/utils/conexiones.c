#include "conexiones.h"

// --------------------------- CLIENTE -------------------------------

int crear_conexion(t_log *logger, char *ip, char *puerto)
{
	struct addrinfo hints, *servinfo;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_UNSPEC;
	hints.ai_socktype = SOCK_STREAM;

	int resultado = getaddrinfo(ip, puerto, &hints, &servinfo);
	if (resultado != 0)
	{
		log_error(logger, "getaddrinfo() fallo contra %s:%s -> %s", ip, puerto, gai_strerror(resultado));
		exit(EXIT_FAILURE);
	}

	int socket_cliente = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);
	if (socket_cliente == -1)
	{
		log_error(logger, "Error creando el socket cliente");
		freeaddrinfo(servinfo);
		exit(EXIT_FAILURE);
	}

	if (connect(socket_cliente, servinfo->ai_addr, servinfo->ai_addrlen) == -1)
	{
		log_error(logger, "Error al conectar con %s:%s", ip, puerto);
		freeaddrinfo(servinfo);
		close(socket_cliente);
		exit(EXIT_FAILURE);
	}

	freeaddrinfo(servinfo);

	return socket_cliente;
}

void enviar_handshake(int socket_cliente, char *nombre_modulo)
{
	t_paquete *paquete = crear_paquete(HANDSHAKE);
	cargar_string_a_paquete(paquete, nombre_modulo);
	enviar_paquete(paquete, socket_cliente);
	eliminar_paquete(paquete);
}

// --------------------------- SERVIDOR -------------------------------

int iniciar_servidor(t_log *logger, char *puerto)
{
	int fd_servidor;
	struct addrinfo hints, *servinfo;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	int resultado = getaddrinfo(NULL, puerto, &hints, &servinfo);
	if (resultado != 0)
	{
		log_error(logger, "getaddrinfo() fallo: %s", gai_strerror(resultado));
		exit(EXIT_FAILURE);
	}

	fd_servidor = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);
	if (fd_servidor == -1)
	{
		log_error(logger, "Error creando el socket del servidor");
		freeaddrinfo(servinfo);
		exit(EXIT_FAILURE);
	}

	setsockopt(fd_servidor, SOL_SOCKET, SO_REUSEADDR, &(int){1}, sizeof(int));

	if (bind(fd_servidor, servinfo->ai_addr, servinfo->ai_addrlen) == -1)
	{
		log_error(logger, "Error al bindear el socket del servidor en el puerto %s", puerto);
		freeaddrinfo(servinfo);
		exit(EXIT_FAILURE);
	}

	if (listen(fd_servidor, SOMAXCONN) == -1)
	{
		log_error(logger, "Error al poner en escucha el servidor en el puerto %s", puerto);
		freeaddrinfo(servinfo);
		exit(EXIT_FAILURE);
	}

	freeaddrinfo(servinfo);

	log_info(logger, "Servidor listo para recibir clientes en el puerto %s", puerto);

	return fd_servidor;
}

int esperar_cliente(int socket_servidor)
{
	struct sockaddr_in dir_cliente;
	socklen_t tam_direccion = sizeof(struct sockaddr_in);

	int socket_cliente = accept(socket_servidor, (struct sockaddr *)&dir_cliente, &tam_direccion);

	return socket_cliente;
}

char *recibir_handshake(t_log *logger, int fd_conexion)
{
	t_buffer *buffer = recibir_paquete(fd_conexion);
	char *nombre_modulo = recibir_string_de_buffer(buffer);
	limpiar_buffer(buffer);

	log_info(logger, "## Módulo: %s", nombre_modulo);

	return nombre_modulo;
}

void enviar_mensaje_de_prueba(t_log *logger, int socket_destino, char *emisor)
{
	char *texto = string_from_format("Paquete de prueba enviado por %s", emisor);

	t_paquete *paquete = crear_paquete(MENSAJE_PRUEBA);
	cargar_string_a_paquete(paquete, texto);
	cargar_uint32_a_paquete(paquete, 12345);
	enviar_paquete(paquete, socket_destino);
	eliminar_paquete(paquete);

	free(texto);

	op_code respuesta = recibir_operacion(socket_destino);
	if (respuesta == OK)
		log_info(logger, "## Paquete de prueba confirmado (OK) por el otro extremo");
	else
		log_warning(logger, "## No se recibió confirmación OK del paquete de prueba (llegó código <%d>)", respuesta);
}

void recibir_mensaje_de_prueba(t_log *logger, int fd_conexion)
{
	t_buffer *buffer = recibir_paquete(fd_conexion);
	char *mensaje = recibir_string_de_buffer(buffer);
	uint32_t valor = recibir_uint32_de_buffer(buffer);
	limpiar_buffer(buffer);

	log_info(logger, "## Llega paquete de prueba: \"%s\" - Valor: %u", mensaje, valor);

	free(mensaje);

	enviar_ok(fd_conexion);
}

// --------------------------- CORE y SCHED -------------------------------

void enviar_solicitud_job(int fd_planificador)
{
	// Sin payload: se manda sólo el op_code (igual que enviar_ok), porque
	// del lado Planificador nadie llama a recibir_paquete() para esto y un
	// t_paquete vacío igual manda un size final que quedaría sin consumir.
	enviar_op_code(fd_planificador, SOLICITUD_JOB);
}

void enviar_job(int fd_core, uint32_t jid, const t_contexto_ejecucion *contexto, const char *path_pseudocodigo)
{
	t_paquete *paquete = crear_paquete(ENVIAR_JOB);
	cargar_uint32_a_paquete(paquete, jid);
	cargar_bytes_a_paquete(paquete, (void *)contexto->registros, sizeof(contexto->registros));
	cargar_string_a_paquete(paquete, (char *)path_pseudocodigo);
	enviar_paquete(paquete, fd_core);
	eliminar_paquete(paquete);
}

bool recibir_job(int fd_core, uint32_t *jid, t_contexto_ejecucion *contexto, char **path_pseudocodigo)
{
    int op;
    while ((op = recibir_operacion(fd_core)) == INTERRUPCION) {
        t_buffer *stale = recibir_paquete(fd_core); limpiar_buffer(stale);
    }
	if (op != ENVIAR_JOB)
		return false;

	t_buffer *buffer = recibir_paquete(fd_core);
	if (buffer->stream == NULL)
	{
		limpiar_buffer(buffer);
		return false;
	}

	*jid = recibir_uint32_de_buffer(buffer);

	int size;
	void *registros = recibir_bytes_de_buffer(buffer, &size);
	if (!registros || size != sizeof(contexto->registros)) { free(registros); limpiar_buffer(buffer); return false; }
	memcpy(contexto->registros, registros, sizeof(contexto->registros));
	free(registros);

	*path_pseudocodigo = recibir_string_de_buffer(buffer);

	limpiar_buffer(buffer);
	return true;
}

void enviar_devolucion_contexto(int fd_planificador, uint32_t jid, const t_contexto_ejecucion *contexto, t_motivo_devolucion motivo)
{
	enviar_devolucion_contexto_con_pagina(fd_planificador, jid, contexto, motivo, 0);
}

void enviar_devolucion_contexto_con_pagina(int fd_planificador, uint32_t jid, const t_contexto_ejecucion *contexto, t_motivo_devolucion motivo, uint32_t pagina)
{
	t_paquete *paquete = crear_paquete(DEVOLUCION_CONTEXTO);
	cargar_uint32_a_paquete(paquete, jid);
	cargar_bytes_a_paquete(paquete, (void *)contexto->registros, sizeof(contexto->registros));
	cargar_int_a_paquete(paquete, (int)motivo);
	cargar_uint32_a_paquete(paquete, pagina);
	enviar_paquete(paquete, fd_planificador);
	eliminar_paquete(paquete);
}

void recibir_devolucion_contexto(int fd_core, uint32_t *jid, t_contexto_ejecucion *contexto, t_motivo_devolucion *motivo)
{
	uint32_t pagina;
	recibir_devolucion_contexto_con_pagina(fd_core, jid, contexto, motivo, &pagina);
}

void recibir_devolucion_contexto_con_pagina(int fd_core, uint32_t *jid, t_contexto_ejecucion *contexto, t_motivo_devolucion *motivo, uint32_t *pagina)
{
	t_buffer *buffer = recibir_paquete(fd_core);

	*jid = recibir_uint32_de_buffer(buffer);

	int size;
	void *registros = recibir_bytes_de_buffer(buffer, &size);
    if (!registros || size != sizeof(contexto->registros)) {
        *jid = UINT32_MAX; *motivo = MOTIVO_ERROR; *pagina = 0;
        free(registros); limpiar_buffer(buffer); return;
    }
	memcpy(contexto->registros, registros, sizeof(contexto->registros));
	free(registros);

	*motivo = (t_motivo_devolucion)recibir_int_de_buffer(buffer);
	*pagina = recibir_uint32_de_buffer(buffer);

	limpiar_buffer(buffer);
}

void enviar_interrupcion(int fd_core, uint32_t jid, t_motivo_devolucion motivo)
{
	t_paquete *paquete = crear_paquete(INTERRUPCION);
	cargar_uint32_a_paquete(paquete, jid);
	cargar_int_a_paquete(paquete, (int)motivo);
	enviar_paquete(paquete, fd_core);
	eliminar_paquete(paquete);
}

bool recibir_interrupcion(int fd_planificador, uint32_t *jid, t_motivo_devolucion *motivo)
{
	if (recibir_operacion(fd_planificador) != INTERRUPCION)
		return false;

	t_buffer *buffer = recibir_paquete(fd_planificador);
	if (buffer->stream == NULL)
	{
		limpiar_buffer(buffer);
		return false;
	}

	*jid = recibir_uint32_de_buffer(buffer);
	*motivo = (t_motivo_devolucion)recibir_int_de_buffer(buffer);

	limpiar_buffer(buffer);
	return true;
}

bool hay_datos_pendientes(int fd)
{
	struct pollfd pfd = { .fd = fd, .events = POLLIN };
	return poll(&pfd, 1, 0) > 0 && (pfd.revents & POLLIN);
}

// --------------------------- SERVICIOS (Checkpoint 3) -------------------------------

void enviar_solicitud_syscall(int fd_planificador, uint32_t jid, t_tipo_syscall tipo,
							   const char *nombre_archivo,
							   const t_rango_fisico *rangos, int cant_rangos)
{
	enviar_solicitud_syscall_ext(fd_planificador, jid, tipo, nombre_archivo, 0, rangos, cant_rangos);
}

void enviar_solicitud_syscall_ext(int fd_planificador, uint32_t jid, t_tipo_syscall tipo,
								  const char *nombre_archivo, uint32_t argumento,
								  const t_rango_fisico *rangos, int cant_rangos)
{
	t_paquete *paquete = crear_paquete(SOLICITUD_SYSCALL);
	cargar_uint32_a_paquete(paquete, jid);
	cargar_int_a_paquete(paquete, (int)tipo);
	cargar_uint32_a_paquete(paquete, argumento);
	// Siempre se manda el string (vacío si no aplica) para no tener framing
	// condicional entre emisor y receptor.
	cargar_string_a_paquete(paquete, (char *)(nombre_archivo ? nombre_archivo : ""));
	cargar_int_a_paquete(paquete, cant_rangos);
	for (int i = 0; i < cant_rangos; i++)
	{
		cargar_uint32_a_paquete(paquete, rangos[i].direccion_fisica);
		cargar_uint32_a_paquete(paquete, rangos[i].tamanio);
	}
	enviar_paquete(paquete, fd_planificador);
	eliminar_paquete(paquete);
}

void recibir_solicitud_syscall(int fd_core, uint32_t *jid, t_tipo_syscall *tipo,
								char **nombre_archivo,
								t_rango_fisico **rangos, int *cant_rangos)
{
	uint32_t argumento;
	recibir_solicitud_syscall_ext(fd_core, jid, tipo, nombre_archivo, &argumento, rangos, cant_rangos);
}

void recibir_solicitud_syscall_ext(int fd_core, uint32_t *jid, t_tipo_syscall *tipo,
								   char **nombre_archivo, uint32_t *argumento,
								   t_rango_fisico **rangos, int *cant_rangos)
{
	t_buffer *buffer = recibir_paquete(fd_core);

	*jid = recibir_uint32_de_buffer(buffer);
	*tipo = (t_tipo_syscall)recibir_int_de_buffer(buffer);
	*argumento = recibir_uint32_de_buffer(buffer);
	*nombre_archivo = recibir_string_de_buffer(buffer);
	*cant_rangos = recibir_int_de_buffer(buffer);
    if (*cant_rangos < 0 || *cant_rangos > buffer->size / (int)sizeof(t_rango_fisico)) {
        *cant_rangos = -1; *rangos = NULL; limpiar_buffer(buffer); return;
    }

	*rangos = malloc(sizeof(t_rango_fisico) * (*cant_rangos));
	for (int i = 0; i < *cant_rangos; i++)
	{
		(*rangos)[i].direccion_fisica = recibir_uint32_de_buffer(buffer);
		(*rangos)[i].tamanio = recibir_uint32_de_buffer(buffer);
	}

	limpiar_buffer(buffer);
}

static bool recibir_respuesta_memoria(int fd, uint32_t *valor, t_resultado_memoria *resultado)
{
	if (recibir_operacion(fd) != RESPUESTA_MEMORIA)
		return false;
	t_buffer *buffer = recibir_paquete(fd);
	int estado = recibir_int_de_buffer(buffer);
	*valor = recibir_uint32_de_buffer(buffer);
	*resultado = (t_resultado_memoria)estado;
	limpiar_buffer(buffer);
	return true;
}

static void enviar_respuesta_memoria(int fd, t_resultado_memoria resultado, uint32_t valor)
{
	t_paquete *paquete = crear_paquete(RESPUESTA_MEMORIA);
	cargar_int_a_paquete(paquete, (int)resultado);
	cargar_uint32_a_paquete(paquete, valor);
	enviar_paquete(paquete, fd);
	eliminar_paquete(paquete);
}

bool placa_crear_job(int fd, uint32_t jid, const char *path)
{
	t_paquete *paquete = crear_paquete(CREAR_JOB);
	cargar_uint32_a_paquete(paquete, jid);
	cargar_string_a_paquete(paquete, (char *)path);
	enviar_paquete(paquete, fd);
	eliminar_paquete(paquete);
	uint32_t valor;
	t_resultado_memoria resultado;
	return recibir_respuesta_memoria(fd, &valor, &resultado) && resultado == RESULTADO_OK;
}

bool placa_finalizar_job(int fd, uint32_t jid)
{
	t_paquete *paquete = crear_paquete(FINALIZAR_JOB);
	cargar_uint32_a_paquete(paquete, jid);
	enviar_paquete(paquete, fd);
	eliminar_paquete(paquete);
	uint32_t valor;
	t_resultado_memoria resultado;
	return recibir_respuesta_memoria(fd, &valor, &resultado) && resultado == RESULTADO_OK;
}

bool placa_asignar_memoria(int fd, uint32_t jid, uint32_t tamanio, uint32_t *direccion)
{
	t_paquete *paquete = crear_paquete(ASIGNAR_MEMORIA);
	cargar_uint32_a_paquete(paquete, jid);
	cargar_uint32_a_paquete(paquete, tamanio);
	enviar_paquete(paquete, fd);
	eliminar_paquete(paquete);
	t_resultado_memoria resultado;
	return recibir_respuesta_memoria(fd, direccion, &resultado) && resultado == RESULTADO_OK;
}

bool placa_liberar_memoria(int fd, uint32_t jid, uint32_t direccion)
{
	t_paquete *paquete = crear_paquete(LIBERAR_MEMORIA);
	cargar_uint32_a_paquete(paquete, jid);
	cargar_uint32_a_paquete(paquete, direccion);
	enviar_paquete(paquete, fd);
	eliminar_paquete(paquete);
	uint32_t valor;
	t_resultado_memoria resultado;
	return recibir_respuesta_memoria(fd, &valor, &resultado) && resultado == RESULTADO_OK;
}

bool placa_obtener_marco(int fd, uint32_t jid, uint32_t pagina, uint32_t *marco, t_resultado_memoria *resultado)
{
	t_paquete *paquete = crear_paquete(OBTENER_MARCO);
	cargar_uint32_a_paquete(paquete, jid);
	cargar_uint32_a_paquete(paquete, pagina);
	enviar_paquete(paquete, fd);
	eliminar_paquete(paquete);
	return recibir_respuesta_memoria(fd, marco, resultado);
}

bool placa_cargar_pagina(int fd, uint32_t jid, uint32_t pagina)
{
	t_paquete *paquete = crear_paquete(CARGAR_PAGINA);
	cargar_uint32_a_paquete(paquete, jid);
	cargar_uint32_a_paquete(paquete, pagina);
	enviar_paquete(paquete, fd);
	eliminar_paquete(paquete);
	uint32_t valor;
	t_resultado_memoria resultado;
	return recibir_respuesta_memoria(fd, &valor, &resultado) && resultado == RESULTADO_OK;
}

bool placa_obtener_instruccion(int fd, uint32_t jid, uint32_t pc, char **instruccion)
{
	t_paquete *paquete = crear_paquete(SOLICITUD_INSTRUCCION);
	cargar_uint32_a_paquete(paquete, jid);
	cargar_uint32_a_paquete(paquete, pc);
	enviar_paquete(paquete, fd);
	eliminar_paquete(paquete);
	if (recibir_operacion(fd) != INSTRUCCION)
		return false;
	t_buffer *buffer = recibir_paquete(fd);
	int estado = recibir_int_de_buffer(buffer);
	*instruccion = recibir_string_de_buffer(buffer);
	limpiar_buffer(buffer);
	return estado == RESULTADO_OK;
}

bool placa_leer_datos(int fd, uint32_t jid, uint32_t direccion_fisica, uint32_t tamanio, void **contenido, int *size)
{
	enviar_lectura_datos(fd, jid, direccion_fisica, tamanio);
	return recibir_datos_leidos(fd, contenido, size);
}

bool placa_escribir_datos(int fd, uint32_t jid, uint32_t direccion_fisica, uint32_t tamanio, const void *contenido)
{
	enviar_escritura_datos(fd, jid, direccion_fisica, tamanio, contenido);
	return recibir_confirmacion_escritura(fd);
}

bool placa_obtener_tam_pagina(int fd, uint32_t *tamanio)
{
	enviar_op_code(fd, OBTENER_TAM_PAGINA);
	t_resultado_memoria resultado;
	return recibir_respuesta_memoria(fd, tamanio, &resultado) && resultado == RESULTADO_OK;
}

void enviar_lectura_datos(int fd_placa, uint32_t jid, uint32_t direccion_fisica, uint32_t tamanio)
{
	t_paquete *paquete = crear_paquete(LEER_DATOS);
	cargar_uint32_a_paquete(paquete, jid);
	cargar_uint32_a_paquete(paquete, direccion_fisica);
	cargar_uint32_a_paquete(paquete, tamanio);
	enviar_paquete(paquete, fd_placa);
	eliminar_paquete(paquete);
}

void recibir_pedido_lectura(int fd_planificador, uint32_t *jid, uint32_t *direccion_fisica, uint32_t *tamanio)
{
	t_buffer *buffer = recibir_paquete(fd_planificador);

	*jid = recibir_uint32_de_buffer(buffer);
	*direccion_fisica = recibir_uint32_de_buffer(buffer);
	*tamanio = recibir_uint32_de_buffer(buffer);

	limpiar_buffer(buffer);
}

void enviar_datos_leidos(int fd_destino, const void *contenido, int tamanio)
{
	t_paquete *paquete = crear_paquete(DATOS_LEIDOS);
	cargar_bytes_a_paquete(paquete, (void *)contenido, tamanio);
	enviar_paquete(paquete, fd_destino);
	eliminar_paquete(paquete);
}

bool recibir_datos_leidos(int fd_placa, void **contenido, int *tamanio)
{
	if (recibir_operacion(fd_placa) != DATOS_LEIDOS)
		return false;

	t_buffer *buffer = recibir_paquete(fd_placa);
	*contenido = recibir_bytes_de_buffer(buffer, tamanio);
	limpiar_buffer(buffer);
	return true;
}

void enviar_escritura_datos(int fd_placa, uint32_t jid, uint32_t direccion_fisica, uint32_t tamanio, const void *contenido)
{
	t_paquete *paquete = crear_paquete(ESCRIBIR_DATOS);
	cargar_uint32_a_paquete(paquete, jid);
	cargar_uint32_a_paquete(paquete, direccion_fisica);
	cargar_uint32_a_paquete(paquete, tamanio);
	cargar_bytes_a_paquete(paquete, (void *)contenido, (int)tamanio);
	enviar_paquete(paquete, fd_placa);
	eliminar_paquete(paquete);
}

void recibir_pedido_escritura(int fd_planificador, uint32_t *jid, uint32_t *direccion_fisica, uint32_t *tamanio, void **contenido)
{
	t_buffer *buffer = recibir_paquete(fd_planificador);

	*jid = recibir_uint32_de_buffer(buffer);
	*direccion_fisica = recibir_uint32_de_buffer(buffer);
	*tamanio = recibir_uint32_de_buffer(buffer);

	int size;
	*contenido = recibir_bytes_de_buffer(buffer, &size);

	limpiar_buffer(buffer);
}

bool recibir_confirmacion_escritura(int fd_placa)
{
	return recibir_operacion(fd_placa) == OK;
}

void enviar_deslockeo_paginas(int fd_placa, uint32_t jid)
{
	t_paquete *paquete = crear_paquete(DESLOCKEO_PAGINAS);
	cargar_uint32_a_paquete(paquete, jid);
	enviar_paquete(paquete, fd_placa);
	eliminar_paquete(paquete);
	if (recibir_operacion(fd_placa) == RESPUESTA_MEMORIA)
	{
		t_buffer *buffer = recibir_paquete(fd_placa);
		limpiar_buffer(buffer);
	}
}

void liberar_conexion(int socket_cliente)
{
	if (socket_cliente > 0)
		close(socket_cliente);
}
