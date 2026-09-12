#ifndef UTILS_CONFIGS_H_
#define UTILS_CONFIGS_H_

#include <stdlib.h>
#include <stdio.h>
#include <commons/log.h>
#include <commons/config.h>

/**
 * @brief Crea (parsea) el archivo de config. Si no existe o es inválido,
 * termina el proceso.
 */
t_config *iniciar_config(char *archivo_config);

/**
 * @brief Crea el logger de un módulo, tanto a archivo como a consola.
 */
t_log *iniciar_logger(char *path_logger, char *nombre_logger, t_log_level nivel);

#endif
