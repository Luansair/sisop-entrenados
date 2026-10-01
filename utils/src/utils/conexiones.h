#ifndef UTILS_CONEXIONES_H_
#define UTILS_CONEXIONES_H_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netdb.h>
#include "shared.h"

// --------------------------- CLIENTE -------------------------------

/**
 * @brief Crea un socket, resuelve ip:puerto y se conecta contra un servidor.
 * Si falla, loguea el error y termina el proceso (exit).
 * @return el file descriptor del socket ya conectado.
 */
int crear_conexion(t_log *logger, char *ip, char *puerto);

/**
 * @brief Envía un HANDSHAKE identificándose ante el otro extremo con el
 * nombre del módulo (ej: "PLANIFICADOR", "CORE 1", "PLACA", "STORAGE").
 */
void enviar_handshake(int socket_cliente, char *nombre_modulo);

// --------------------------- SERVIDOR -------------------------------

/**
 * @brief Crea, bindea y pone en escucha un socket servidor en el puerto dado.
 * @return el file descriptor del socket servidor.
 */
int iniciar_servidor(t_log *logger, char *puerto);

/**
 * @brief Bloquea hasta que llegue un cliente nuevo al socket servidor.
 * @return el file descriptor de la conexión aceptada.
 */
int esperar_cliente(int socket_servidor);

/**
 * @brief Dado que ya se recibió el op_code HANDSHAKE en fd_conexion, recibe
 * el paquete con el nombre del módulo que se está identificando, loguea
 * "## Módulo: <nombre>" y devuelve ese nombre (el llamador debe hacer free).
 */
char *recibir_handshake(t_log *logger, int fd_conexion);

/**
 * @brief Envía y espera confirmación (OK) de un mensaje de prueba serializado,
 * usado para validar que la conexión y la serialización funcionan de punta a
 * punta (Checkpoint 1: Conexiones y Serialización).
 */
void enviar_mensaje_de_prueba(t_log *logger, int socket_destino, char *emisor);

/**
 * @brief Recibe el mensaje de prueba enviado por enviar_mensaje_de_prueba,
 * lo loguea y responde OK.
 */
void recibir_mensaje_de_prueba(t_log *logger, int fd_conexion);

/**
 * @brief Cierra la conexión (wrapper de close, para legibilidad).
 */

// --------------------------- CORE y SCHED -------------------------------

typedef struct t_job_ctx t_job_ctx;

struct t_job_ctx {
    uint32_t id;
    uint32_t registros[14];
};
/*
void enviar_solicitud_job(int socket_sched, int id_core);
t_job_ctx recibir_job(int socket_sched);
enviar_solicitud_instruccion(int socket_placa, int id_core, uint32_t jid, uint32_t pc_core);
char* recibir_instruccion(int socket_placa);
void enviar_solicitud_syscall(int socket_sched, int id_core, uint32_t jid, char *syscall);
bool recibir_respuesta_syscall(int socket_sched);
bool se_reciben_datos(int socket_sched);
char* recibir_interrupcion(int socket_sched);
void enviar_contexto(int socket_sched);
bool recibir_confirmacion_contexto(int socket_sched);
*/

void liberar_conexion(int socket_cliente);

#endif
