#ifndef CORE_EXECUTION_CONTEXT_H
#define CORE_EXECUTION_CONTEXT_H

#include "../registros.h"
#include "../client/core_client.h"
#include "../utils/page_run_array.h"

typedef struct t_exec_ctx {
    int jid;
    t_registros *registros;
    t_core_client *client;
    t_page_run_array *page_runs;
    uint32_t single_addr;
} t_exec_ctx;

#endif  // CORE_EXECUTION_CONTEXT_H