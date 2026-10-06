#include "decodificador.h"
#include "registros.h"

typedef void (*t_exec_func)(const t_instruccion *inst, t_registros *registros);

void ejecutar_instruccion(const t_instruccion *inst, t_registros *registros);