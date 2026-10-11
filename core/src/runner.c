#include "runner.h"
#include <stddef.h>

// TODO: retorno -1 en error, 0 si todo sale ok para loggear problemas desde afuera!

void ejecutar_noop(const t_instruccion *inst, t_registros *registros) {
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
    uint32_t valor = 0;

    if (inst->parametros[1].tipo == PARAM_REG)
        obtener_valor_registro(registros, inst->parametros[1].value.nombre_reg, &valor);
    else valor = inst->parametros[1].value.numero;
    
    setear_valor_registro(registros, inst->parametros[0].value.nombre_reg, valor);
    incrementar_pc(registros);
}

void ejecutar_sum(const t_instruccion *inst, t_registros *registros) {
    uint32_t primer_sumando = 0;
    uint32_t segundo_sumando = 0;

    if (obtener_valor_registro(registros, inst->parametros[0].value.nombre_reg, &primer_sumando) == -1) {
        incrementar_pc(registros);
        return;
    }

    if (inst->parametros[1].tipo == PARAM_REG)
        obtener_valor_registro(registros, inst->parametros[1].value.nombre_reg, &segundo_sumando);
    else segundo_sumando = inst->parametros[1].value.numero;

    uint32_t resultado = primer_sumando + segundo_sumando;

    if (setear_valor_registro(registros, inst->parametros[0].value.nombre_reg, resultado) == -1) {
        incrementar_pc(registros);
        return;
    }

    incrementar_pc(registros);
}

void ejecutar_sub(const t_instruccion *inst, t_registros *registros) {
    uint32_t primer_sumando = 0;
    uint32_t segundo_sumando = 0;

    if (obtener_valor_registro(registros, inst->parametros[0].value.nombre_reg, &primer_sumando) == -1) {
        incrementar_pc(registros);
        return;
    }

    if (inst->parametros[1].tipo == PARAM_REG)
        obtener_valor_registro(registros, inst->parametros[1].value.nombre_reg, &segundo_sumando);
    else segundo_sumando = inst->parametros[1].value.numero;

    uint32_t resultado = primer_sumando - segundo_sumando;

    if (setear_valor_registro(registros, inst->parametros[0].value.nombre_reg, resultado) == -1) {
        incrementar_pc(registros);
        return;
    }

    incrementar_pc(registros);
}

void ejecutar_jnz(const t_instruccion *inst, t_registros *registros) {
    uint32_t valor = 0;

    if (obtener_valor_registro(registros, inst->parametros[0].value.nombre_reg, &valor) == -1) {
        incrementar_pc(registros);
        return;
    }

    if (valor == 0) {
        incrementar_pc(registros);
        return;
    }
    setear_valor_registro(registros, REG_PC, inst->parametros[1].value.numero);
}

void ejecutar_init_job(const t_instruccion *inst, t_registros *registros) {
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
    //[INST_BACKWARD] = ejecutar_backward,
    //[INST_UPDATE] = ejecutar_update,
    //[INST_ALLOC] = ejecutar_alloc,
    //[INST_FREE] = ejecutar_free,
    //[INST_LOAD_BATCH] = ejecutar_load_batch,
    //[INST_LABEL] = ejecutar_label,
    //[INST_REPORT] = ejecutar_report,
    //[INST_SAVE_CHECKPOINT] = ejecutar_save_checkpoint,
    //[INST_LOAD_CHECKPOINT] = ejecutar_load_checkpoint,
    //[INST_DELETE_CHECKPOINT] = ejecutar_delete_checkpoint,
    [INST_INIT_JOB] = ejecutar_init_job
};

void ejecutar_instruccion(const t_instruccion *inst, t_registros *registros) {
    if(!inst || !registros) return;
    if (inst->nombre >= INST_UNKNOWN || exec_table[inst->nombre] == NULL) {
        // log error
        return;
    }
    exec_table[inst->nombre](inst, registros);
    // Si les parece se puede poner el incrementar pc aca, pero ojo con el JNZ.
}