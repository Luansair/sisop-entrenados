#include "training_executor.h"

t_exec_result foward(const t_instruccion *inst, t_registros *regs) {
    reg_name e1_reg;
    reg_name e2_reg;
    reg_name e3_reg;
    reg_name accum_reg;
    
    if (obt_reg_param_inst(inst, PARAM_1, &e1_reg) != 0) return error_result;
    if (obt_reg_param_inst(inst, PARAM_2, &e2_reg) != 0) return error_result;
    if (obt_reg_param_inst(inst, PARAM_3, &e3_reg) != 0) return error_result;
    if (obt_reg_param_inst(inst, PARAM_4, &accum_reg) != 0) return error_result;

    uint32_t e1_val;
    uint32_t e2_val;
    uint32_t accum;

    if (obtener_valor_registro(regs, e1_reg, &e1_val) != 0) return error_result;
    if (obtener_valor_registro(regs, e2_reg, &e2_val) != 0) return error_result;
    if (obtener_valor_registro(regs, accum_reg, &accum) != 0) return error_result;

    accum = accum + e1_val * e2_val;
    uint32_t e3_val = accum;

    if (setear_valor_registro(regs, e3_reg, e3_val) != 0) return error_result;

    return continue_result;
}

t_exec_result backward(const t_instruccion *inst, t_registros *regs) {
    reg_name e1_reg;
    reg_name e2_reg;
    reg_name e3_reg;
    reg_name accum_reg;
    
    if (obt_reg_param_inst(inst, PARAM_1, &e1_reg) != 0) return error_result;
    if (obt_reg_param_inst(inst, PARAM_2, &e2_reg) != 0) return error_result;
    if (obt_reg_param_inst(inst, PARAM_3, &e3_reg) != 0) return error_result;
    if (obt_reg_param_inst(inst, PARAM_4, &accum_reg) != 0) return error_result;

    uint32_t e1_val;
    uint32_t e2_val;
    uint32_t accum;

    if (obtener_valor_registro(regs, e1_reg, &e1_val) != 0) return error_result;
    if (obtener_valor_registro(regs, e2_reg, &e2_val) != 0) return error_result;
    if (obtener_valor_registro(regs, accum_reg, &accum) != 0) return error_result;

    accum = accum - e1_val * e2_val;
    uint32_t e3_val = accum;

    if (setear_valor_registro(regs, e3_reg, e3_val) != 0) return error_result;

    return continue_result;
}

t_exec_result update(const t_instruccion *inst, t_registros *regs) {
    reg_name e1_reg;
    reg_name e2_reg;
    reg_name e3_reg;

    if (obt_reg_param_inst(inst, PARAM_1, &e1_reg) != 0) return error_result;
    if (obt_reg_param_inst(inst, PARAM_2, &e2_reg) != 0) return error_result;
    if (obt_reg_param_inst(inst, PARAM_3, &e3_reg) != 0) return error_result;
 
    uint32_t e1_val;
    uint32_t e2_val;
    uint32_t e3_val;

    if (obtener_valor_registro(regs, e1_reg, &e1_val) != 0) return error_result;
    if (obtener_valor_registro(regs, e2_reg, &e2_val) != 0) return error_result;
    if (obtener_valor_registro(regs, e3_reg, &e3_val) != 0) return error_result;

    e2_val = (e2_val + e1_val) / 2;
    e3_val = e3_val - e2_val;

    if (setear_valor_registro(regs, e2_reg, e2_val) != 0) return error_result;
    if (setear_valor_registro(regs, e3_reg, e3_val) != 0) return error_result;

    return continue_result;
}


static t_training_handler train_handlers[] = {
    [INST_FORWARD] = foward,
    [INST_BACKWARD] = backward,
    [INST_UPDATE] = update
};

t_exec_result execute_training(const t_instruccion *inst, t_registros *regs) {
    if (!inst) return error_result;
    if (!regs) return error_result;

    nombre_inst inst_name;
    obt_nombre_inst(inst, &inst_name);

    if (inst_name >= INST_UNKNOWN || !train_handlers[inst_name]) {
        return error_result;
    }

    return train_handlers[inst_name](inst, regs);
}
