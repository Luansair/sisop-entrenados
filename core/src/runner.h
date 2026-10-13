#ifndef CORE_RUNNER_H
#define CORE_RUNNER_H

#include "registros.h"
#include "instruccion.h"

typedef int (*t_exec_func)(const t_instruccion *inst, t_registros *registros);

// Ejecuta la instrucción. Retorna -1 si hubo error (REG_PC no cambia), 0 si todo ok.
int ejecutar_instruccion(const t_instruccion *inst, t_registros *registros);

#endif  // CORE_RUNNER_H
