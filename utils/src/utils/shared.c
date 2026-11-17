#include "shared.h"
#include <errno.h>
#include <limits.h>

static bool enviar_todo(int fd, const void *data, size_t size) {
    size_t offset = 0;
    while (offset < size) {
        ssize_t n = send(fd, (const char *)data + offset, size - offset, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { shutdown(fd, SHUT_RDWR); return false; }
        offset += n;
    }
    return true;
}
static bool recibir_todo(int fd, void *data, size_t size) {
    size_t offset = 0;
    while (offset < size) {
        ssize_t n = recv(fd, (char *)data + offset, size - offset, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        offset += n;
    }
    return true;
}

// ------------------------------------------------------------------
// Armado / destrucción de paquetes
// ------------------------------------------------------------------

void crear_buffer(t_paquete *paquete)
{
	paquete->buffer = malloc(sizeof(t_buffer));
	paquete->buffer->size = 0;
	paquete->buffer->stream = NULL;
}

t_paquete *crear_paquete(op_code codigo_operacion)
{
	t_paquete *paquete = malloc(sizeof(t_paquete));
	paquete->codigo_operacion = codigo_operacion;
	crear_buffer(paquete);
	return paquete;
}

void limpiar_buffer(t_buffer *buffer)
{
	if (buffer == NULL)
		return;

	free(buffer->stream);
	free(buffer);
}

void eliminar_paquete(t_paquete *paquete)
{
	if (paquete == NULL)
		return;

	free(paquete->buffer->stream);
	free(paquete->buffer);
	free(paquete);
}

// ------------------------------------------------------------------
// Carga de datos en un paquete (serialización)
// ------------------------------------------------------------------

static void agregar_al_buffer(t_paquete *paquete, void *valor, int tamanio)
{
    if (!tamanio) return;
    if (tamanio < 0 || !valor || tamanio > INT_MAX - paquete->buffer->size) abort();
	paquete->buffer->stream = realloc(paquete->buffer->stream, paquete->buffer->size + tamanio);
	memcpy(paquete->buffer->stream + paquete->buffer->size, valor, tamanio);
	paquete->buffer->size += tamanio;
}

void cargar_int_a_paquete(t_paquete *paquete, int numero)
{
	agregar_al_buffer(paquete, &numero, sizeof(int));
}

void cargar_uint32_a_paquete(t_paquete *paquete, uint32_t numero)
{
	agregar_al_buffer(paquete, &numero, sizeof(uint32_t));
}

void cargar_int64_a_paquete(t_paquete *paquete, int64_t numero)
{
	agregar_al_buffer(paquete, &numero, sizeof(int64_t));
}

void cargar_string_a_paquete(t_paquete *paquete, char *string)
{
	int tamanio_string = strlen(string) + 1;
	agregar_al_buffer(paquete, &tamanio_string, sizeof(int));
	agregar_al_buffer(paquete, string, tamanio_string);
}

void cargar_bytes_a_paquete(t_paquete *paquete, void *bytes, int size)
{
	agregar_al_buffer(paquete, &size, sizeof(int));
	agregar_al_buffer(paquete, bytes, size);
}

// ------------------------------------------------------------------
// Envío / recepción por socket
// ------------------------------------------------------------------

static void *serializar_paquete(t_paquete *paquete, int bytes_totales)
{
	void *magic = malloc(bytes_totales);
	int desplazamiento = 0;

	memcpy(magic + desplazamiento, &(paquete->codigo_operacion), sizeof(int));
	desplazamiento += sizeof(int);
	memcpy(magic + desplazamiento, &(paquete->buffer->size), sizeof(int));
	desplazamiento += sizeof(int);
	memcpy(magic + desplazamiento, paquete->buffer->stream, paquete->buffer->size);

	return magic;
}

void enviar_paquete(t_paquete *paquete, int socket_cliente)
{
	int bytes_totales = paquete->buffer->size + 2 * sizeof(int);
	void *a_enviar = serializar_paquete(paquete, bytes_totales);

    enviar_todo(socket_cliente, a_enviar, bytes_totales);

	free(a_enviar);
}

void enviar_op_code(int fd_conexion, op_code codigo)
{
    enviar_todo(fd_conexion, &codigo, sizeof(op_code));
}

void enviar_ok(int fd_conexion)
{
	enviar_op_code(fd_conexion, OK);
}

int recibir_operacion(int socket_cliente)
{
	op_code codigo_operacion;
    if (!recibir_todo(socket_cliente, &codigo_operacion, sizeof(op_code)))
		return -1;

	return codigo_operacion;
}

void *recibir_buffer(int *size, int socket_cliente)
{
	void *buffer;

    if (!recibir_todo(socket_cliente, size, sizeof(int)) || *size < 0)
	{
		*size = 0;
		return NULL;
	}

    buffer = malloc(*size ? (size_t)*size : 1);
    if (!buffer) { *size = 0; return NULL; }

    if (*size > 0 && !recibir_todo(socket_cliente, buffer, *size))
	{
		free(buffer);
		*size = 0;
		return NULL;
	}

	return buffer;
}

t_buffer *recibir_paquete(int socket_cliente)
{
	t_buffer *buffer = malloc(sizeof(t_buffer));
	int size;

	buffer->stream = recibir_buffer(&size, socket_cliente);
	buffer->size = size;

	return buffer;
}

// ------------------------------------------------------------------
// Extracción de datos de un buffer recibido (deserialización)
// ------------------------------------------------------------------

static void consumir_del_buffer(t_buffer *buffer, void *destino, int tamanio)
{
    if (!tamanio) return;
    if (tamanio < 0 || !buffer || !buffer->stream || buffer->size < tamanio) {
        if (destino && tamanio > 0) memset(destino, 0, tamanio);
        if (buffer) { free(buffer->stream); buffer->stream = NULL; buffer->size = 0; }
        return;
    }
	memcpy(destino, buffer->stream, tamanio);

	int nuevo_size = buffer->size - tamanio;

	if (nuevo_size <= 0)
	{
		free(buffer->stream);
		buffer->stream = NULL;
		buffer->size = 0;
		return;
	}

	void *resto = malloc(nuevo_size);
	memcpy(resto, buffer->stream + tamanio, nuevo_size);
	free(buffer->stream);
	buffer->stream = resto;
	buffer->size = nuevo_size;
}

int recibir_int_de_buffer(t_buffer *buffer)
{
	int valor;
	consumir_del_buffer(buffer, &valor, sizeof(int));
	return valor;
}

uint32_t recibir_uint32_de_buffer(t_buffer *buffer)
{
	uint32_t valor;
	consumir_del_buffer(buffer, &valor, sizeof(uint32_t));
	return valor;
}

int64_t recibir_int64_de_buffer(t_buffer *buffer)
{
	int64_t valor;
	consumir_del_buffer(buffer, &valor, sizeof(int64_t));
	return valor;
}

void *recibir_bytes_de_buffer(t_buffer *buffer, int *size)
{
	consumir_del_buffer(buffer, size, sizeof(int));
    if (*size < 0 || *size > buffer->size) { *size = -1; return NULL; }
	void *datos = malloc(*size ? (size_t)*size : 1);
    if (!datos) { *size = -1; return NULL; }
	consumir_del_buffer(buffer, datos, *size);

	return datos;
}

char *recibir_string_de_buffer(t_buffer *buffer)
{
	int size;
	char *string = recibir_bytes_de_buffer(buffer, &size);
    if (size <= 0 || !string || string[size-1] != '\0') { free(string); return NULL; }
	return string;
}
