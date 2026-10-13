#ifndef ENTRENADOS_CORE_H
#define ENTRENADOS_CORE_H

#include <commons/log.h>
#include "registros.h"
#include "instruccion.h"
#include "core_client.h"

// Handles the execution cycle of instructions.
typedef struct t_core t_core;

typedef enum t_exec_result {
    EXEC_OK,
    EXEC_YIELD,
    EXEC_EXIT,
    EXEC_ERROR
} t_exec_result;

t_core *core_create(int core_id, t_log *logger, t_core_client *client);
void core_destroy(t_core *core);

int core_run(t_core *core);
void core_stop(t_core *core);


#endif // ENTRENADOS_CORE_H