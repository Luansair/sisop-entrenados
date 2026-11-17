#include "basic_executor.h"
#include <stddef.h>

int ejecutar_noop(const t_instruccion *inst, t_registros *registros) {
    if (!inst || !registros) return -1;

    incrementar_pc(registros);
    return 0;
}

int ejecutar_set(const t_instruccion *inst, t_registros *registros) {
    if (!inst || !registros) return -1;

    reg_name reg_dest; 
    if (obt_reg_param_inst(inst, PARAM_1, &reg_dest) == -1) return -1;
    
    uint32_t valor = 0;
    tipo_parametro tipo_param;
    reg_name reg_param;

    obt_tipo_param_inst(inst, PARAM_2, &tipo_param);
    switch (tipo_param) {
        case PARAM_REG:
            obt_reg_param_inst(inst, PARAM_2, &reg_param);
            obtener_valor_registro(registros, reg_param, &valor);
            break;
        case PARAM_NUMBER:
            obt_num_param_inst(inst, PARAM_2, &valor);
            break;
        default:
            return -1; // Tipo de parametro no soportado
    }

    setear_valor_registro(registros, reg_dest, valor);
    if (reg_dest != REG_PC) incrementar_pc(registros);
    return 0;
}

int ejecutar_sum(const t_instruccion *inst, t_registros *registros) {
    uint32_t primer_sumando = 0;
    uint32_t segundo_sumando = 0;

    reg_name reg_dest; 
    if (obt_reg_param_inst(inst, PARAM_1, &reg_dest) == -1) return -1;

    if (obtener_valor_registro(registros, reg_dest, &primer_sumando) == -1) return -1;

    tipo_parametro tipo_param;
    reg_name reg_param;

    obt_tipo_param_inst(inst, PARAM_2, &tipo_param);
    switch (tipo_param) {
        case PARAM_REG:
            obt_reg_param_inst(inst, PARAM_2, &reg_param);
            obtener_valor_registro(registros, reg_param, &segundo_sumando);
            break;
        case PARAM_NUMBER:
            obt_num_param_inst(inst, PARAM_2, &segundo_sumando);
            break;
        default:
            return -1; // Tipo de parametro no soportado
    }

    uint32_t resultado = primer_sumando + segundo_sumando;

    if (setear_valor_registro(registros, reg_dest, resultado) == -1) return -1;

    if (reg_dest != REG_PC) incrementar_pc(registros);
    return 0;
}

// Resta al registro del primer parámetro el valor pasado como segundo parámetro.
int ejecutar_sub(const t_instruccion *inst, t_registros *registros) {
    uint32_t primer_sumando = 0;
    uint32_t segundo_sumando = 0;

    reg_name reg_dest; 
    if (obt_reg_param_inst(inst, PARAM_1, &reg_dest) == -1) return -1;

    if (obtener_valor_registro(registros, reg_dest, &primer_sumando) == -1) return -1;

    tipo_parametro tipo_param;
    reg_name reg_param;

    obt_tipo_param_inst(inst, PARAM_2, &tipo_param);
    switch (tipo_param) {
        case PARAM_REG:
            obt_reg_param_inst(inst, PARAM_2, &reg_param);
            obtener_valor_registro(registros, reg_param, &segundo_sumando);
            break;
        case PARAM_NUMBER:
            obt_num_param_inst(inst, PARAM_2, &segundo_sumando);
            break;
        default:
            return -1; // Tipo de parametro no soportado
    }

    uint32_t resultado = primer_sumando - segundo_sumando;

    if (setear_valor_registro(registros, reg_dest, resultado) == -1) return -1;

    if (reg_dest != REG_PC) incrementar_pc(registros);
    return 0;
}

int ejecutar_jnz(const t_instruccion *inst, t_registros *registros) {
    uint32_t cond = 0;
    uint32_t num_inst;
    reg_name reg_cond;

    if (obt_reg_param_inst(inst, PARAM_1, &reg_cond) == -1) return -1;

    if (obtener_valor_registro(registros, reg_cond, &cond) == -1) return -1;

    if (cond == 0) {
        incrementar_pc(registros);
        return 0;
    }

    if (obt_num_param_inst(inst, PARAM_2, &num_inst) == -1) return -1;

    setear_valor_registro(registros, REG_PC, num_inst);
    return 0;
}

// Dispatch table for basic instruction handlers. Indexed by nombre_inst.
static t_basic_handler basic_handlers[] = {
    [INST_NOOP] = ejecutar_noop,
    [INST_SET] = ejecutar_set,
    [INST_SUM] = ejecutar_sum,
    [INST_SUB] = ejecutar_sub,
    [INST_JNZ] = ejecutar_jnz,
};

int execute_basic_inst(const t_instruccion *inst, t_registros *registros) {
    if(!inst || !registros) return -1;

    tipo_inst tipo = TYPE_UNKNOWN;
    obt_tipo_inst(inst, &tipo);

    if (tipo != TYPE_BASIC) return -1;

    nombre_inst nombre_inst = INST_UNKNOWN;
    obt_nombre_inst(inst, &nombre_inst);

    if ((size_t)nombre_inst >= sizeof(basic_handlers) / sizeof(basic_handlers[0]) ||
        basic_handlers[nombre_inst] == NULL) return -1;

    return basic_handlers[nombre_inst](inst, registros);
}
