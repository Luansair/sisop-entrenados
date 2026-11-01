#ifndef CORE_H_
#define CORE_H_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <commons/log.h>
#include <commons/config.h>
#include "../../utils/src/utils/shared.h"
#include "../../utils/src/utils/conexiones.h"
#include "../../utils/src/utils/configs.h"

// ------------------------------ CONFIG ------------------------------

extern t_config *config_core;
extern t_log *logger_core;
extern t_log_level log_level;

extern char *identificador_core;

extern char *ip_planificador;
extern char *puerto_planificador;
extern char *ip_placa;
extern char *puerto_placa;
extern uint32_t tam_pagina_core;

// ------------------------------ CONEXIONES ------------------------------

extern int socket_planificador;
extern int socket_placa;

void leer_config_core(t_config *config);

/**
 * @brief Se conecta contra el Planificador, envía el HANDSHAKE
 * identificándose (ej: "CORE 1") y manda un paquete de prueba serializado.
 */
void conectar_con_planificador(void);

/**
 * @brief Se conecta contra la Placa, envía el HANDSHAKE identificándose
 * (ej: "CORE 1") y manda un paquete de prueba serializado.
 */
void conectar_con_placa(void);

void liberar_recursos(int signal);

#endif
