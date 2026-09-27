#include "runner.h"

void ejecutar_noop(constt_instruccion *inst, t_registros *registros) {
    // N o o o p e, ..., nup
    incrementar_pc(registros);
}

void ejecutar_exit(const t_instruccion *inst, t_registros *registros) {
    // No hace nada realmente...
    // Se puede agregar una funcion al decodificador para chequear si es SYSCALL.
    // Ninguna syscall hace algo aca... n u u u p
    incrementar_pc(registros);
}

void ejecutar_forward(const t_instruccion *inst, t_registros *registros) {
    // No hace nada por ahora, esto se implementa la proxima entrega!
    incrementar_pc(registros);
}

void ejecutar_set(const t_instruccion *inst, t_registros *registros) {
    uint32_t valor = inst->parametros[1].tipo == PARAM_REG 
                    ? obtener_valor_registro(registros, inst->parametros[1].value.nombre_reg)
                    : inst->parametros[1].value.numero;
    
    setear_valor_registro(registros, inst->parametros[0].value.nombre_reg, valor);
    incrementar_pc(registros);
}

// TODO : Implementar faltantes.
// Los que no entren en el checkpoint se pueden quitar de la tabla o bien implementar vacios

t_exec_func exec_table[] = {
    [INST_NOOP] = ejecutar_noop,
    [INST_EXIT] = ejecutar_exit,
    [INST_SET] = ejecutar_set,
    [INST_SUM] = ejecutar_sum,
    [INST_SUB] = ejecutar_sub,
    [INST_JNZ] = ejecutar_jnz,
    [INST_FORWARD] = ejecutar_forward,
    [INST_BACKWARD] = ejecutar_backward,
    [INST_UPDATE] = ejecutar_update,
    [INST_ALLOC] = ejecutar_alloc,
    [INST_FREE] = ejecutar_free,
    [INST_LOAD_BATCH] = ejecutar_load_batch,
    [INST_LABEL] = ejecutar_label,
    [INST_REPORT] = ejecutar_report,
    [INST_SAVE_CHECKPOINT] = ejecutar_save_checkpoint,
    [INST_LOAD_CHECKPOINT] = ejecutar_load_checkpoint,
    [INST_DELETE_CHECKPOINT] = ejecutar_delete_checkpoint,
    [INST_INIT_JOB] = ejecutar_init_job
};

void ejecutar_instruccion(const t_instruccion *inst, t_registros *registros) {
    if (inst->name >= INST_UNKNOWN || exec_table[inst->name] == NULL) {
        // log error
        return;
    }
    exec_table[inst->name](inst, registros);
    // Si les parece se puede poner el incrementar pc aca, pero ojo con el JNZ.
}