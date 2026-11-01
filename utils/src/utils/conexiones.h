#ifndef UTILS_CONEXIONES_H_
#define UTILS_CONEXIONES_H_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netdb.h>
#include <poll.h>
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

/**
 * @brief El Core le pide un Job al Planificador (sin más payload que el
 * op_code: el Planificador ya identifica al Core por el fd de la conexión).
 */
void enviar_solicitud_job(int fd_planificador);

/**
 * @brief El Planificador le asigna un Job a un Core: le manda el JID, su
 * contexto de ejecución y el path del pseudocódigo a ejecutar.
 *
 * El path viajando acá es una simplificación del Checkpoint 2 (todavía no
 * hay Placa/MMU): en el diseño final el Core pediría cada instrucción a la
 * Placa por PC, no tendría el archivo completo de antemano.
 */
void enviar_job(int fd_core, uint32_t jid, const t_contexto_ejecucion *contexto, const char *path_pseudocodigo);

/**
 * @brief Lado Core de enviar_job(). Devuelve false si la conexión se cerró.
 * *path_pseudocodigo queda reservado con malloc, el llamador debe hacer free.
 */
bool recibir_job(int fd_core, uint32_t *jid, t_contexto_ejecucion *contexto, char **path_pseudocodigo);

/**
 * @brief El Core le devuelve al Planificador el contexto actualizado de un
 * Job al liberar el Core (fin de quantum, EXIT, syscall bloqueante, etc).
 */
void enviar_devolucion_contexto(int fd_planificador, uint32_t jid, const t_contexto_ejecucion *contexto, t_motivo_devolucion motivo);
void enviar_devolucion_contexto_con_pagina(int fd_planificador, uint32_t jid, const t_contexto_ejecucion *contexto, t_motivo_devolucion motivo, uint32_t pagina);

/**
 * @brief Lado Planificador de enviar_devolucion_contexto().
 */
void recibir_devolucion_contexto(int fd_core, uint32_t *jid, t_contexto_ejecucion *contexto, t_motivo_devolucion *motivo);
void recibir_devolucion_contexto_con_pagina(int fd_core, uint32_t *jid, t_contexto_ejecucion *contexto, t_motivo_devolucion *motivo, uint32_t *pagina);

/**
 * @brief El Planificador le avisa a un Core que debe desalojar al Job que
 * está ejecutando (hoy sólo se usa para fin de Quantum).
 */
void enviar_interrupcion(int fd_core, uint32_t jid, t_motivo_devolucion motivo);

/**
 * @brief Lado Core de enviar_interrupcion(). Devuelve false si la conexión
 * se cerró.
 */
bool recibir_interrupcion(int fd_planificador, uint32_t *jid, t_motivo_devolucion *motivo);

/**
 * @brief Chequea de forma NO bloqueante si hay datos para leer en el socket
 * (usado por el Core para detectar una Interrupción en medio del ciclo de
 * instrucción sin quedarse bloqueado esperándola).
 */
bool hay_datos_pendientes(int fd);

// --------------------------- SERVICIOS (Checkpoint 3) -------------------------------

/**
 * @brief El Core le pide al Planificador que ejecute una syscall de Servicio
 * (LOAD_BATCH/LABEL/REPORT). "rangos" es un par [DireccionFisica;Tamaño] por
 * cada página involucrada (la traducción ya la hizo la MMU del Core).
 * "nombre_archivo" sólo aplica a LOAD_BATCH; para las demás se manda "".
 */
void enviar_solicitud_syscall(int fd_planificador, uint32_t jid, t_tipo_syscall tipo,
							   const char *nombre_archivo,
							   const t_rango_fisico *rangos, int cant_rangos);
void enviar_solicitud_syscall_ext(int fd_planificador, uint32_t jid, t_tipo_syscall tipo,
								  const char *nombre_archivo, uint32_t argumento,
								  const t_rango_fisico *rangos, int cant_rangos);

/**
 * @brief Lado Planificador de enviar_solicitud_syscall(). *nombre_archivo y
 * *rangos quedan reservados con malloc, el llamador debe hacer free de ambos.
 */
void recibir_solicitud_syscall(int fd_core, uint32_t *jid, t_tipo_syscall *tipo,
								char **nombre_archivo,
								t_rango_fisico **rangos, int *cant_rangos);
void recibir_solicitud_syscall_ext(int fd_core, uint32_t *jid, t_tipo_syscall *tipo,
								   char **nombre_archivo, uint32_t *argumento,
								   t_rango_fisico **rangos, int *cant_rangos);

bool placa_crear_job(int fd, uint32_t jid, const char *path);
bool placa_finalizar_job(int fd, uint32_t jid);
bool placa_asignar_memoria(int fd, uint32_t jid, uint32_t tamanio, uint32_t *direccion);
bool placa_liberar_memoria(int fd, uint32_t jid, uint32_t direccion);
bool placa_obtener_marco(int fd, uint32_t jid, uint32_t pagina, uint32_t *marco, t_resultado_memoria *resultado);
bool placa_cargar_pagina(int fd, uint32_t jid, uint32_t pagina);
bool placa_obtener_instruccion(int fd, uint32_t jid, uint32_t pc, char **instruccion);
bool placa_leer_datos(int fd, uint32_t jid, uint32_t direccion_fisica, uint32_t tamanio, void **contenido, int *size);
bool placa_escribir_datos(int fd, uint32_t jid, uint32_t direccion_fisica, uint32_t tamanio, const void *contenido);
bool placa_obtener_tam_pagina(int fd, uint32_t *tamanio);

/**
 * @brief Pide a la Placa el contenido de un rango de memoria de un Job.
 */
void enviar_lectura_datos(int fd_placa, uint32_t jid, uint32_t direccion_fisica, uint32_t tamanio);

/**
 * @brief Lado Placa de enviar_lectura_datos(): recibe el pedido (ya se
 * consumió el op_code LEER_DATOS del dispatcher).
 */
void recibir_pedido_lectura(int fd_planificador, uint32_t *jid, uint32_t *direccion_fisica, uint32_t *tamanio);

/**
 * @brief Respuesta de la Placa a una lectura: el contenido leído.
 */
void enviar_datos_leidos(int fd_destino, const void *contenido, int tamanio);

/**
 * @brief Espera la respuesta de enviar_lectura_datos(). *contenido queda
 * reservado con malloc, el llamador debe hacer free. Devuelve false si la
 * conexión se cerró o llegó un op_code inesperado.
 */
bool recibir_datos_leidos(int fd_placa, void **contenido, int *tamanio);

/**
 * @brief Pide a la Placa escribir contenido en un rango de memoria de un Job.
 */
void enviar_escritura_datos(int fd_placa, uint32_t jid, uint32_t direccion_fisica, uint32_t tamanio, const void *contenido);

/**
 * @brief Lado Placa de enviar_escritura_datos(). *contenido queda reservado
 * con malloc, el llamador debe hacer free.
 */
void recibir_pedido_escritura(int fd_planificador, uint32_t *jid, uint32_t *direccion_fisica, uint32_t *tamanio, void **contenido);

/**
 * @brief Espera la confirmación (OK) de enviar_escritura_datos().
 */
bool recibir_confirmacion_escritura(int fd_placa);

/**
 * @brief Le avisa a la Placa que deslockee todas las páginas de un Job
 * (fin de una syscall que opera sobre memoria). No espera respuesta.
 */
void enviar_deslockeo_paginas(int fd_placa, uint32_t jid);

void liberar_conexion(int socket_cliente);

#endif
