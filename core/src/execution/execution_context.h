#ifndef CORE_EXECUTION_CONTEXT_H
#define CORE_EXECUTION_CONTEXT_H

#include <registros.h>
#include <client/core_client.h>
#include <memory/page_run_array.h>

/// @brief Old name. This is more of a syscall context/args to execute syscalls.
typedef struct t_exec_ctx {
    int jid;                      ///< Current job ID
    t_registros *registros;       ///< Part of the current job state
    t_core_client *client;        ///< To communicate with the Scheduler
    t_page_run_array *page_runs;  ///< For syscalls that operate in the job's memory
} t_exec_ctx;

#endif  // CORE_EXECUTION_CONTEXT_H