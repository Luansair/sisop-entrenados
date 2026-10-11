#ifndef CORE_DECODIFICADOR_H
#define CORE_DECODIFICADOR_H

#include "registros.h"
#include "instruccion.h"
#include <stdint.h>
#include <stdbool.h>

t_instruccion *decodificar_instruccion(char *linea);
bool es_syscall(const t_instruccion *inst);

#endif  // CORE_DECODIFICADOR_H
