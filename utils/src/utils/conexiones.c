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
	if (recibir_operacion(fd_core) != ENVIAR_JOB)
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
	memcpy(contexto->registros, registros, sizeof(contexto->registros));
	free(registros);

	*path_pseudocodigo = recibir_string_de_buffer(buffer);

	limpiar_buffer(buffer);
	return true;
}

void enviar_devolucion_contexto(int fd_planificador, uint32_t jid, const t_contexto_ejecucion *contexto, t_motivo_devolucion motivo)
{
	t_paquete *paquete = crear_paquete(DEVOLUCION_CONTEXTO);
	cargar_uint32_a_paquete(paquete, jid);
	cargar_bytes_a_paquete(paquete, (void *)contexto->registros, sizeof(contexto->registros));
	cargar_int_a_paquete(paquete, (int)motivo);
	enviar_paquete(paquete, fd_planificador);
	eliminar_paquete(paquete);
}

void recibir_devolucion_contexto(int fd_core, uint32_t *jid, t_contexto_ejecucion *contexto, t_motivo_devolucion *motivo)
{
	t_buffer *buffer = recibir_paquete(fd_core);

	*jid = recibir_uint32_de_buffer(buffer);

	int size;
	void *registros = recibir_bytes_de_buffer(buffer, &size);
	memcpy(contexto->registros, registros, sizeof(contexto->registros));
	free(registros);

	*motivo = (t_motivo_devolucion)recibir_int_de_buffer(buffer);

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

void liberar_conexion(int socket_cliente)
{
	if (socket_cliente > 0)
		close(socket_cliente);
}
