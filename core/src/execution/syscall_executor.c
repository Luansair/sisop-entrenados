#include "syscall_executor.h"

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

    if (core_client_request_alloc(ctx->client, ctx->jid, alloc_size) == -1) {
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

    if (setear_valor_registro(ctx->registros, addr_reg, addr) == -1) {
        return error_result;
    }

    incrementar_pc(ctx->registros);
    return continue_result;
}


t_exec_result syscall_free(const t_instruccion *inst, t_exec_ctx *ctx) {
    if (!inst || !ctx) return error_result;

    reg_name addr_reg;
    if (obt_reg_param_inst(inst, PARAM_1, &addr_reg) != 0) {
        return error_result;
    }

    uint32_t free_addr;
    if (obtener_valor_registro(ctx->registros, addr_reg, &free_addr) != 0) {
        return error_result;
    }

    if (core_client_request_free(ctx->client, ctx->jid, free_addr) != 0) {
        return error_result;
    }

    if (core_client_wait_free_ack(ctx->client) != 0) {
        return error_result;
    }

    incrementar_pc(ctx->registros);
    return continue_result;
}


t_exec_result syscall_load_batch(const t_instruccion *inst, t_exec_ctx *ctx) {
    if (!inst || !ctx) return error_result;
    
    char *file_name;
    if (obt_str_param_inst(inst, PARAM_1, &file_name) != 0) {
        return error_result;
    }

    reg_name size_reg;
    if (obt_reg_param_inst(inst, PARAM_3, &size_reg) != 0) {
        return error_result;
    }

    uint32_t load_size;
    if (obtener_valor_registro(ctx->registros, size_reg, &load_size) != 0) {
        return error_result;
    }

    if (core_client_request_load_batch(
        ctx->client, 
        file_name, 
        load_size, 
        ctx->page_runs) != 0) {
        return error_result;
    }

    incrementar_pc(ctx->registros);
    return (t_exec_result){
        .status = EXEC_YIELD, 
        .reason = REASON_BLOCKING_SYSCALL
    };
}

t_exec_result syscall_label(const t_instruccion *inst, t_exec_ctx *ctx) {
    if (!inst || !ctx) return error_result;

    reg_name size_reg;
    if (obt_reg_param_inst(inst, PARAM_2, &size_reg) != 0) return error_result;

    uint32_t label_size;
    if (obtener_valor_registro(ctx->registros, size_reg, &label_size) != 0)
        return error_result;
    
    if (core_client_request_label(ctx->client, label_size, ctx->page_runs) != 0)
        return error_result;
    
    incrementar_pc(ctx->registros);
    return (t_exec_result){
        .status = EXEC_YIELD, 
        .reason = REASON_BLOCKING_SYSCALL
    };
}

t_exec_result syscall_report(const t_instruccion *inst, t_exec_ctx *ctx) {
    if (!inst || !ctx) return error_result;

    reg_name size_reg;
    if (obt_reg_param_inst(inst, PARAM_2, &size_reg) != 0) return error_result;

    uint32_t report_size;
    if (obtener_valor_registro(ctx->registros, size_reg, &report_size) != 0)
        return error_result;
    
    if (core_client_request_report(ctx->client, report_size, ctx->page_runs) != 0)
        return error_result;
    
    incrementar_pc(ctx->registros);
    return (t_exec_result){
        .status = EXEC_YIELD, 
        .reason = REASON_BLOCKING_SYSCALL
    };
}

t_exec_result syscall_save_checkpoint(const t_instruccion *inst, t_exec_ctx *ctx) {
    if (!inst || !ctx) return error_result;

    char *checkpoint_name;
    if (obt_str_param_inst(inst, PARAM_1, &checkpoint_name) != 0) return error_result;

    reg_name size_reg;
    if (obt_reg_param_inst(inst, PARAM_3, &size_reg) != 0) return error_result;

    uint32_t checkpoint_size;
    if (obtener_valor_registro(ctx->registros, size_reg, &checkpoint_size) != 0) return error_result;

    if (core_client_request_save_checkpoint(ctx->client, checkpoint_name, checkpoint_size, ctx->page_runs) != 0) {
        return error_result;
    }

    incrementar_pc(ctx->registros);
    return (t_exec_result){
        .status = EXEC_YIELD, 
        .reason = REASON_BLOCKING_SYSCALL
    };
}


t_exec_result syscall_load_checkpoint(const t_instruccion *inst, t_exec_ctx *ctx) {
    if (!inst || !ctx) return error_result;

    char *checkpoint_name;
    if (obt_str_param_inst(inst, PARAM_1, &checkpoint_name) != 0) return error_result;

    reg_name size_reg;
    if (obt_reg_param_inst(inst, PARAM_3, &size_reg) != 0) return error_result;

    uint32_t checkpoint_size;
    if (obtener_valor_registro(ctx->registros, size_reg, &checkpoint_size) != 0) return error_result;

    if (core_client_request_load_checkpoint(ctx->client, checkpoint_name, checkpoint_size, ctx->page_runs) != 0) {
        return error_result;
    }

    incrementar_pc(ctx->registros);
    return (t_exec_result){
        .status = EXEC_YIELD, 
        .reason = REASON_BLOCKING_SYSCALL
    };
}

t_exec_result syscall_delete_checkpoint(const t_instruccion *inst, t_exec_ctx *ctx) {
    if (!inst || !ctx) return error_result;

    char *checkpoint_name;
    if (obt_str_param_inst(inst, PARAM_1, &checkpoint_name) != 0) return error_result;

    if (core_client_request_delete_checkpoint(ctx->client, checkpoint_name) != 0) {
        return error_result;
    }

    incrementar_pc(ctx->registros);
    return (t_exec_result){
        .status = EXEC_YIELD, 
        .reason = REASON_BLOCKING_SYSCALL
    };
}

// Init job syscall: the scheduler only receives the name.
t_exec_result syscall_init_job(const t_instruccion *inst, t_exec_ctx *ctx) {
    if (!inst || !ctx) return error_result;

    char *job_name;
    if (obt_str_param_inst(inst, PARAM_1, &job_name) != 0) return error_result;

    if (core_client_request_init_job(ctx->client, job_name) != 0) {
        return error_result;
    }

    incrementar_pc(ctx->registros);
    return (t_exec_result){
        .status = EXEC_YIELD, 
        .reason = REASON_BLOCKING_SYSCALL
    };
}

static t_syscall_handler syscall_handlers[] = {
    [INST_EXIT] = syscall_exit,
    [INST_ALLOC] = syscall_alloc,
    [INST_FREE] = syscall_free,
    [INST_LOAD_BATCH] = syscall_load_batch,
    [INST_LABEL] = syscall_label,
    [INST_REPORT] = syscall_report,
    [INST_SAVE_CHECKPOINT] = syscall_save_checkpoint,
    [INST_LOAD_CHECKPOINT] = syscall_load_checkpoint,
    [INST_DELETE_CHECKPOINT] = syscall_delete_checkpoint,
    [INST_INIT_JOB] = syscall_init_job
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
