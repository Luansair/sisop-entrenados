#include "training_executor.h"

t_exec_result foward(const t_instruccion *inst, t_registros *regs) {
    return continue_result;
}

t_exec_result backward(const t_instruccion *inst, t_registros *regs) {
    return continue_result;
}

t_exec_result update(const t_instruccion *inst, t_registros *regs) {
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
