#ifndef UTILS_SHARED_H_
#define UTILS_SHARED_H_

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>
#include <commons/collections/list.h>
#include <unistd.h>
#include <sys/socket.h>

/*
 * op_code: códigos de operación compartidos por todos los módulos
 * (Planificador, Core, Placa, Storage).
 *
 * Conexiones y Serialización) sólo necesita HANDSHAKE,
 * MENSAJE_PRUEBA, OK y ERROR. A medida que se implementen los próximos
 * checkpoints (Syscalls, Memoria/Paginación, Storage/Journaling) se irán
 * agregando acá los códigos que hagan falta, sin tocar los ya existentes.
 */
typedef enum
{
	OK,
	ERROR,
	HANDSHAKE,
	MENSAJE,
	MENSAJE_PRUEBA,

	// Checkpoint 2: protocolo de planificación Core <-> Planificador.
	SOLICITUD_JOB,
	ENVIAR_JOB,
	DEVOLUCION_CONTEXTO,
	INTERRUPCION,

	// Checkpoint 3: syscalls de Servicios (Loader/Labeler/Logger) Core -> Planificador,
	// y operaciones de memoria Planificador -> Placa.
	SOLICITUD_SYSCALL,
	LEER_DATOS,
	DATOS_LEIDOS,
	ESCRIBIR_DATOS,
	DESLOCKEO_PAGINAS,
	SOLICITUD_INSTRUCCION,
	INSTRUCCION,
	CREAR_JOB,
	FINALIZAR_JOB,
	ASIGNAR_MEMORIA,
	LIBERAR_MEMORIA,
	OBTENER_MARCO,
	CARGAR_PAGINA,
	RESPUESTA_MEMORIA,
	RESPUESTA_SYSCALL,
	OBTENER_TAM_PAGINA,
    GUARDAR_CHECKPOINT, CARGAR_CHECKPOINT, ELIMINAR_CHECKPOINT, RESPUESTA_CHECKPOINT

} op_code;

typedef struct
{
	int size;
	void *stream;
} t_buffer;

typedef struct
{
	op_code codigo_operacion;
	t_buffer *buffer;
} t_paquete;

/*
 * Motivo por el cual un Core devuelve el contexto de un Job al Planificador
 * (fin de quantum, EXIT, syscall bloqueante o page fault).
 */
typedef enum
{
	MOTIVO_QUANTUM,
	MOTIVO_EXIT,
	MOTIVO_SYSCALL_BLOQUEANTE,
	MOTIVO_PAGE_FAULT,
    MOTIVO_ERROR
} t_motivo_devolucion;

/*
 * Cantidad de registros de ejecución de un Job (PC, P0-P5, AX-DX, E1-E3).
 * Debe coincidir con el enum nombre_registro de core/src/registros.h: el
 * contexto se serializa/deserializa como bytes crudos en ese mismo orden.
 */
#define CANT_REGISTROS_CONTEXTO 14

typedef struct
{
	uint32_t registros[CANT_REGISTROS_CONTEXTO];
} t_contexto_ejecucion;

/*
 * Syscalls de Servicios (Loader/Labeler/Logger). LOAD_BATCH/LABEL/REPORT en
 * el pseudocódigo del Job.
 */
typedef enum
{
	SYSCALL_INIT_JOB,
	SYSCALL_ALLOC,
	SYSCALL_FREE,
	SYSCALL_LOAD_BATCH,
	SYSCALL_LABEL,
	SYSCALL_REPORT,
    SYSCALL_SAVE_CHECKPOINT, SYSCALL_LOAD_CHECKPOINT, SYSCALL_DELETE_CHECKPOINT
} t_tipo_syscall;

typedef enum
{
	RESULTADO_OK,
	RESULTADO_PAGE_FAULT,
	RESULTADO_ERROR
} t_resultado_memoria;

/*
 * Una syscall que opera sobre memoria puede abarcar más de una página: el
 * Core traduce el rango lógico completo en uno de estos pares por cada
 * página involucrada.
 */
typedef struct
{
	uint32_t direccion_fisica;
	uint32_t tamanio;
} t_rango_fisico;

// ------------------------------------------------------------------
// Armado / destrucción de paquetes
// ------------------------------------------------------------------

t_paquete *crear_paquete(op_code codigo_operacion);

void crear_buffer(t_paquete *paquete);

void eliminar_paquete(t_paquete *paquete);

void limpiar_buffer(t_buffer *buffer);

// ------------------------------------------------------------------
// Carga de datos en un paquete (serialización)
// ------------------------------------------------------------------

void cargar_int_a_paquete(t_paquete *paquete, int numero);

void cargar_uint32_a_paquete(t_paquete *paquete, uint32_t numero);

void cargar_int64_a_paquete(t_paquete *paquete, int64_t numero);

void cargar_string_a_paquete(t_paquete *paquete, char *string);

void cargar_bytes_a_paquete(t_paquete *paquete, void *bytes, int size);

// ------------------------------------------------------------------
// Envío / recepción por socket
// ------------------------------------------------------------------

void enviar_paquete(t_paquete *paquete, int socket_cliente);

void enviar_op_code(int fd_conexion, op_code codigo);

void enviar_ok(int fd_conexion);

int recibir_operacion(int socket_cliente);

void *recibir_buffer(int *size, int socket_cliente);

t_buffer *recibir_paquete(int socket_cliente);

// ------------------------------------------------------------------
// Extracción de datos de un buffer recibido (deserialización)
// Cada función consume del buffer lo que lee, en el mismo orden
// en que fue cargado del lado emisor.
// ------------------------------------------------------------------

int recibir_int_de_buffer(t_buffer *buffer);

uint32_t recibir_uint32_de_buffer(t_buffer *buffer);

int64_t recibir_int64_de_buffer(t_buffer *buffer);

char *recibir_string_de_buffer(t_buffer *buffer);

void *recibir_bytes_de_buffer(t_buffer *buffer, int *size);

#endif
