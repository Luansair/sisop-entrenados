#ifndef ENTRENADOS_CORE_H
#define ENTRENADOS_CORE_H

#include <commons/log.h>
#include "registros.h"
#include "instruction/instruccion.h"
#include "client/core_client.h"

// Handles the execution cycle of instructions.
typedef struct t_core t_core;

t_core *core_create(
    int core_id, 
    t_log *logger, 
    t_core_client *client,
    uint32_t page_size
);
void core_destroy(t_core *core);

int core_run(t_core *core);
void core_stop(t_core *core);


#endif // ENTRENADOS_CORE_H