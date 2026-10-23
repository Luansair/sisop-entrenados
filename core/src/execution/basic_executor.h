#ifndef CORE_BASIC_EXECUTOR_H
#define CORE_BASIC_EXECUTOR_H

#include "../registros.h"
#include "../instruction/instruccion.h"

typedef int (*t_basic_handler)(const t_instruccion *inst, t_registros *registros);

// Executes a basic instruction. Depending on the instruction it may modify the registers. Returns 0 on success, -1 on error.
int execute_basic_inst(const t_instruccion *inst, t_registros *registros);

#endif  // CORE_BASIC_EXECUTOR_H
