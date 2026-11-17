#include "training_executor.h"

t_exec_result execute_training(const t_instruccion *inst, t_registros *regs) {
    if (!inst || !regs) return error_result;
    nombre_inst name;
    uint32_t e1, e2, e3;
    if (obt_nombre_inst(inst, &name) != 0 ||
        obtener_valor_registro(regs, REG_E1, &e1) != 0 ||
        obtener_valor_registro(regs, REG_E2, &e2) != 0) return error_result;
    if (name == INST_UPDATE) {
        if (obtener_valor_registro(regs, REG_E3, &e3) != 0) return error_result;
        e2 = (e2 + e1) / 2;
        e3 -= e2;
        setear_valor_registro(regs, REG_E2, e2);
    } else if (name == INST_FORWARD || name == INST_BACKWARD) {
        reg_name accumulator;
        uint32_t value;
        if (obt_reg_param_inst(inst, PARAM_4, &accumulator) != 0 ||
            obtener_valor_registro(regs, accumulator, &value) != 0) return error_result;
        e3 = name == INST_FORWARD ? value + e1 * e2 : value - e1 * e2;
        setear_valor_registro(regs, accumulator, e3);
    } else return error_result;
    setear_valor_registro(regs, REG_E3, e3);
    incrementar_pc(regs);
    return continue_result;
}
