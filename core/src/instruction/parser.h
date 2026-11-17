#ifndef CORE_PARSER_H
#define CORE_PARSER_H

#include "../registros.h"
#include "instruccion.h"
#include <stdint.h>
#include <stdbool.h>

t_instruccion *parse_instruction(const char *linea);

#endif  // CORE_PARSER_H
