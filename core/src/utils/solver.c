#include "solver.h"
#include <memory/training_register_address_index.h>

int solve_basic(t_instruccion *inst, t_registros *regs, t_mem_operands *operands_out) {
    operands_out->kind = MEM_OP_NONE;
    return 0;
}

int solve_alloc(t_instruccion *inst, t_registros *regs, t_mem_operands *operands_out) {
    operands_out->kind = MEM_OP_NONE;
    return 0;
}

int solve_free(t_instruccion *inst, t_registros *regs, t_mem_operands *operands_out) {
    reg_name addr_reg;
    if (obt_reg_param_inst(inst, PARAM_1, &addr_reg) == -1) return -1;

    uint32_t free_addr;
    if (obtener_valor_registro(regs, addr_reg, &free_addr) == -1) return -1;

    operands_out->kind = MEM_OP_SINGLE;
    operands_out->base_logic_addr = free_addr;
    operands_out->size = 0; // FREE doesn't have a size parameter

    return 0;
}

int solve_load_batch(t_instruccion *inst, t_registros *regs, t_mem_operands *operands_out) {
    reg_name addr_reg;
    reg_name size_reg;

    if (obt_reg_param_inst(inst, PARAM_1, &addr_reg) == -1) return -1;
    if (obt_reg_param_inst(inst, PARAM_2, &size_reg) == -1) return -1;

    uint32_t load_addr;
    if (obtener_valor_registro(regs, addr_reg, &load_addr) == -1) return -1;

    uint32_t load_size;
    if (obtener_valor_registro(regs, size_reg, &load_size) == -1) return -1;

    operands_out->kind = MEM_OP_RANGE;
    operands_out->base_logic_addr = load_addr;
    operands_out->size = load_size;

    return 0;
}

int solve_label(t_instruccion *inst, t_registros *regs, t_mem_operands *operands_out) {
    reg_name addr_reg;
    reg_name size_reg;
    if (obt_reg_param_inst(inst, PARAM_1, &addr_reg) == -1) return -1;
    if (obt_reg_param_inst(inst, PARAM_2, &size_reg) == -1) return -1;

    uint32_t label_addr;
    if (obtener_valor_registro(regs, addr_reg, &label_addr) == -1) return -1;

    uint32_t label_size;
    if (obtener_valor_registro(regs, size_reg, &label_size) == -1) return -1;

    operands_out->kind = MEM_OP_RANGE;
    operands_out->base_logic_addr = label_addr;
    operands_out->size = label_size;

    return 0;
}

int solve_report(t_instruccion *inst, t_registros *regs, t_mem_operands *operands_out) {
    reg_name addr_reg;
    reg_name size_reg;
    if (obt_reg_param_inst(inst, PARAM_1, &addr_reg) == -1) return -1;
    if (obt_reg_param_inst(inst, PARAM_2, &size_reg) == -1) return -1;

    uint32_t report_addr;
    if (obtener_valor_registro(regs, addr_reg, &report_addr) == -1) return -1;

    uint32_t report_size;
    if (obtener_valor_registro(regs, size_reg, &report_size) == -1) return -1;

    operands_out->kind = MEM_OP_RANGE;
    operands_out->base_logic_addr = report_addr;
    operands_out->size = report_size;

    return 0;
}

int solve_training(
    t_instruccion *inst, 
    t_registros *regs, 
    t_mem_operands *operands_out) {

    reg_name e1_addr_reg;
    reg_name e2_addr_reg;
    reg_name e3_addr_reg;
    if (obt_reg_param_inst(inst, PARAM_1, &e1_addr_reg) != 0) return -1;
    if (obt_reg_param_inst(inst, PARAM_2, &e2_addr_reg) != 0) return -1;
    if (obt_reg_param_inst(inst, PARAM_3, &e3_addr_reg) != 0) return -1;
 
    uint32_t e1_logic_addr;
    uint32_t e2_logic_addr;
    uint32_t e3_logic_addr;
    if (obtener_valor_registro(regs, e1_addr_reg, &e1_logic_addr) != 0) return -1;
    if (obtener_valor_registro(regs, e2_addr_reg, &e2_logic_addr) != 0) return -1;
    if (obtener_valor_registro(regs, e3_addr_reg, &e3_logic_addr) != 0) return -1;
    
    operands_out->kind = MEM_OP_TRAIN;
    operands_out->base_logic_addr = 0;
    operands_out->size = 0;
    operands_out->addrs.lav[REG_E1_ADDR] = e1_logic_addr;
    operands_out->addrs.lav[REG_E2_ADDR] = e2_logic_addr;
    operands_out->addrs.lav[REG_E3_ADDR] = e3_logic_addr;

    return 0;
}

static t_mem_ops_resolver solvers[] = {
    [INST_NOOP] = solve_basic,
    [INST_SET] = solve_basic,
    [INST_SUM] = solve_basic,
    [INST_SUB] = solve_basic,
    [INST_JNZ] = solve_basic,
    [INST_ALLOC] = solve_alloc,
    [INST_FREE] = solve_free,
    [INST_LOAD_BATCH] = solve_load_batch,
    [INST_LABEL] = solve_label,
    [INST_REPORT] = solve_report,
    // [INST_SAVE_CHECKPOINT] = solve_alloc,  <- Checkpoint 4!
    // [INST_DELETE_CHECKPOINT] = solve_free, <- Checkpoint 4!
    [INST_FORWARD] = solve_training,
    [INST_BACKWARD] = solve_training,
    [INST_UPDATE] = solve_training,
    [INST_UNKNOWN] = NULL // Default case for unsupported instructions
};

int mem_operands_resolve(t_instruccion *inst, t_registros *regs, t_mem_operands *operands_out) {
    if (!inst) return -1;
    if (!regs) return -1;
    if (!operands_out) return -1;

    nombre_inst inst_name;
    if (obt_nombre_inst(inst, &inst_name) == -1) {
        return -1;
    }

    t_mem_ops_resolver solver = solvers[inst_name];
    if (!solver) return -1;

    return solver(inst, regs, operands_out);
}