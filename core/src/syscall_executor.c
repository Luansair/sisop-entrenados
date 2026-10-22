#include "syscall_executor.h"

// An error ocurred
static const t_exec_result error_result = {EXEC_ERROR, REASON_ERROR};
static const t_exec_result continue_result = {EXEC_CONTINUE, REASON_NONE};

// Do nothing, return and expect the core to Yield to sched.
t_exec_result syscall_exit(const t_instruccion *inst, t_exec_ctx *ctx) {
    if (!inst || !ctx) {
        return error_result;
    }
    return (t_exec_result){.status = EXEC_YIELD, .reason = REASON_EXIT};
}

// Asks for size bytes to be allocated and stores the logical address in the given register (instruction parameter).
t_exec_result syscall_alloc(const t_instruccion *inst, t_exec_ctx *ctx) {
    if (!inst || !ctx) return error_result;
    reg_name size_reg;

    if (obt_reg_param_inst(inst, PARAM_2, &size_reg) == -1) {
        return error_result;
    }

    uint32_t alloc_size;
    if (obtener_valor_registro(ctx->registros, size_reg, &alloc_size) == -1) {
        return error_result;
    }

    if (core_client_req_alloc(ctx->client, ctx->jid, alloc_size) == -1) {
        return error_result;
    }

    uint32_t addr;
    if (core_client_wait_alloc_addr(ctx->client, &addr) == -1) {
        return error_result;
    }

    reg_name addr_reg;
    if (obt_reg_param_inst(inst, PARAM_1, &addr_reg) == -1) {
        return error_result;
    }

    if (asignar_valor_registro(ctx->registros, addr_reg, addr) == -1) {
        return error_result;
    }

    incrementar_pc(ctx->registros);
    return continue_result;
}

static t_syscall_handler syscall_handlers[] = {
    [INST_EXIT] = syscall_exit,
    [INST_ALLOC] = syscall_alloc,
    // [INST_FREE] = syscall_free,
    // [INST_LOAD_BATCH] = syscall_load_batch,
    // [INST_SAVE_CHECKPOINT] = syscall_save_checkpoint,
    // [INST_LOAD_CHECKPOINT] = syscall_load_checkpoint,
    // [INST_DELETE_CHECKPOINT] = syscall_delete_checkpoint,
    // [INST_INIT_JOB] = syscall_init_job
};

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
