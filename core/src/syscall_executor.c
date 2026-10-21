#include "syscall_executor.h"

static t_syscall_handler syscall_handlers[] = {
    [INST_EXIT] = syscall_exit,
    [INST_ALLOC] = syscall_alloc,
    [INST_FREE] = syscall_free,
    [INST_LOAD_BATCH] = syscall_load_batch,
    [INST_SAVE_CHECKPOINT] = syscall_save_checkpoint,
    [INST_LOAD_CHECKPOINT] = syscall_load_checkpoint,
    [INST_DELETE_CHECKPOINT] = syscall_delete_checkpoint,
    [INST_INIT_JOB] = syscall_init_job
};

static const t_exec_result error_result = {EXEC_ERROR, REASON_ERROR};

t_exec_result execute_syscall(const t_instruccion *inst, t_exec_ctx *ctx) {
    if (!inst || !ctx) {
        return error_result;
    }

    nombre_inst nombre;
    obt_nombre_inst(inst, &nombre);

    if (nombre >= INST_UNKNOWN || !syscall_handlers[nombre]) {
        return error_result;
    }

    return syscall_handlers[nombre](inst, ctx);
}
