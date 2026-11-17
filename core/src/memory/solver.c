#include "solver.h"
#include <memory/training_register_address_index.h>

int solve_basic(t_instruccion *inst, t_registros *regs, t_mem_operands *operands_out) {
    operands_out->layout = MEM_ADDR_LAYOUT_NONE;
    return 0;
}

int solve_alloc(t_instruccion *inst, t_registros *regs, t_mem_operands *operands_out) {
    operands_out->layout = MEM_ADDR_LAYOUT_NONE;
    return 0;
}

/// @brief This syscall uses the logical address so no translation is needed...
int solve_free(t_instruccion *inst, t_registros *regs, t_mem_operands *operands_out) {
    operands_out->layout = MEM_ADDR_LAYOUT_NONE;
    return 0;
}

int solve_load_batch(t_instruccion *inst, t_registros *regs, t_mem_operands *operands_out) {
    reg_name addr_reg;
    reg_name size_reg;

    if (obt_reg_param_inst(inst, PARAM_2, &addr_reg) == -1) return -1;
    if (obt_reg_param_inst(inst, PARAM_3, &size_reg) == -1) return -1;

    uint32_t load_addr;
    if (obtener_valor_registro(regs, addr_reg, &load_addr) == -1) return -1;

    uint32_t load_size;
    if (obtener_valor_registro(regs, size_reg, &load_size) == -1) return -1;

    operands_out->layout = MEM_ADDR_LAYOUT_RANGE;
    operands_out->logic_addr = load_addr;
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

    operands_out->layout = MEM_ADDR_LAYOUT_RANGE;
    operands_out->logic_addr = label_addr;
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

    operands_out->layout = MEM_ADDR_LAYOUT_RANGE;
    operands_out->logic_addr = report_addr;
    operands_out->size = report_size;

    return 0;
}

/// @brief Helper function to retrieve the logical addresses from the registers.
int solve_train(t_instruccion *inst, t_registros *regs, t_logic_addrs *addrs_out) {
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

    addrs_out->lav[REG_E1_ADDR] = e1_logic_addr;
    addrs_out->lav[REG_E2_ADDR] = e2_logic_addr;
    addrs_out->lav[REG_E3_ADDR] = e3_logic_addr;
    return 0;
}

int solve_forward(
    t_instruccion *inst, 
    t_registros *regs, 
    t_mem_operands *operands_out) {

    if (solve_train(inst, regs, &operands_out->lmw.addrs) != 0) return -1;
    operands_out->layout = MEM_ADDR_LAYOUT_SPARSE;

    operands_out->lmw.op[REG_E1_ADDR] = MEM_OP_READ;
    operands_out->lmw.op[REG_E2_ADDR] = MEM_OP_READ;
    operands_out->lmw.op[REG_E3_ADDR] = MEM_OP_WRITE;

    return 0;
}

int solve_backward(
    t_instruccion *inst, 
    t_registros *regs, 
    t_mem_operands *operands_out) {

    if (solve_train(inst, regs, &operands_out->lmw.addrs) != 0) return -1;
    operands_out->layout = MEM_ADDR_LAYOUT_SPARSE;

    operands_out->lmw.op[REG_E1_ADDR] = MEM_OP_READ;
    operands_out->lmw.op[REG_E2_ADDR] = MEM_OP_READ;
    operands_out->lmw.op[REG_E3_ADDR] = MEM_OP_WRITE;

    return 0;
}

int solve_update(
    t_instruccion *inst, 
    t_registros *regs, 
    t_mem_operands *operands_out) {

    t_logic_addrs addrs;
    if (solve_train(inst, regs, &addrs) != 0) return -1;
    operands_out->lmw.addrs = addrs;
    operands_out->layout = MEM_ADDR_LAYOUT_SPARSE;

    operands_out->lmw.op[REG_E1_ADDR] = MEM_OP_READ;
    operands_out->lmw.op[REG_E2_ADDR] = MEM_OP_RW;
    operands_out->lmw.op[REG_E3_ADDR] = MEM_OP_RW;

    return 0;
}

static t_mem_ops_resolver solvers[] = {
    [INST_NOOP] = solve_basic,
    [INST_EXIT] = solve_basic,
    [INST_INIT_JOB] = solve_basic,
    [INST_DELETE_CHECKPOINT] = solve_basic,
    [INST_SAVE_CHECKPOINT] = solve_load_batch,
    [INST_LOAD_CHECKPOINT] = solve_load_batch,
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
    [INST_FORWARD] = solve_forward,
    [INST_BACKWARD] = solve_backward,
    [INST_UPDATE] = solve_update,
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
