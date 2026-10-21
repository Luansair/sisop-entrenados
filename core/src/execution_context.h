#ifndef CORE_EXECUTION_CONTEXT_H
#define CORE_EXECUTION_CONTEXT_H

#include "registros.h"
#include "core_client.h"

typedef struct t_exec_ctx {
    int jid;
    t_registros *registros;
    t_core_client *client;
} t_exec_ctx;

#endif  // CORE_EXECUTION_CONTEXT_H