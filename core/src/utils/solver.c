#include "solver.h"

int solve_alloc(t_instruccion *inst, t_registros *regs, uint32_t *raw_logic_addr_out, uint32_t *size_out) {
    if (!inst || !regs || !raw_logic_addr_out || !size_out) {
        return -1;
    }

    reg_name size_reg; 
    if (obt_reg_param_inst(inst, PARAM_1, &size_reg) == -1) return -1;

    uint32_t alloc_size; 
    if (obtener_valor_registro(regs, size_reg, &alloc_size) == -1) return -1;

    *size_out = alloc_size;
    *raw_logic_addr_out = 0; // ALLOC doesn't have a specific address

    return 0;
}

int solve_free(t_instruccion *inst, t_registros *regs, uint32_t *raw_logic_addr_out, uint32_t *size_out) {
    if (!inst || !regs || !raw_logic_addr_out || !size_out) return -1;
    reg_name addr_reg;
    if (obt_reg_param_inst(inst, PARAM_1, &addr_reg) == -1) return -1;

    uint32_t free_addr;
    if (obtener_valor_registro(regs, addr_reg, &free_addr) == -1) return -1;

    *raw_logic_addr_out = free_addr;
    *size_out = 0; // FREE doesn't have a size parameter
    return 0;
}

int solve_load_batch(t_instruccion *inst, t_registros *regs, uint32_t *raw_logic_addr_out, uint32_t *size_out) {
    if (!inst || !regs || !raw_logic_addr_out || !size_out) return -1;
    reg_name addr_reg;
    reg_name size_reg;

    if (obt_reg_param_inst(inst, PARAM_1, &addr_reg) == -1) return -1;
    if (obt_reg_param_inst(inst, PARAM_2, &size_reg) == -1) return -1;

    uint32_t load_addr;
    if (obtener_valor_registro(regs, addr_reg, &load_addr) == -1) return -1;

    uint32_t load_size;
    if (obtener_valor_registro(regs, size_reg, &load_size) == -1) return -1;

    *raw_logic_addr_out = load_addr;
    *size_out = load_size;

    return 0;
}

int solve_label(t_instruccion *inst, t_registros *regs, uint32_t *raw_logic_addr_out, uint32_t *size_out) {
    if (!inst || !regs || !raw_logic_addr_out || !size_out) return -1;
    reg_name addr_reg;
    reg_name size_reg;
    if (obt_reg_param_inst(inst, PARAM_1, &addr_reg) == -1) return -1;
    if (obt_reg_param_inst(inst, PARAM_2, &size_reg) == -1) return -1;

    uint32_t label_addr;
    if (obtener_valor_registro(regs, addr_reg, &label_addr) == -1) return -1;

    uint32_t label_size;
    if (obtener_valor_registro(regs, size_reg, &label_size) == -1) return -1;

    *raw_logic_addr_out = label_addr;
    *size_out = label_size;
    return 0;
}

int solve_report(t_instruccion *inst, t_registros *regs, uint32_t *raw_logic_addr_out, uint32_t *size_out) {
    if (!inst || !regs || !raw_logic_addr_out || !size_out) return -1;
    reg_name addr_reg;
    reg_name size_reg;
    if (obt_reg_param_inst(inst, PARAM_1, &addr_reg) == -1) return -1;
    if (obt_reg_param_inst(inst, PARAM_2, &size_reg) == -1) return -1;

    uint32_t report_addr;
    if (obtener_valor_registro(regs, addr_reg, &report_addr) == -1) return -1;

    uint32_t report_size;
    if (obtener_valor_registro(regs, size_reg, &report_size) == -1) return -1;

    *raw_logic_addr_out = report_addr;
    *size_out = report_size;
    return 0;
}

static t_mem_op_solver solvers[] = {
    [INST_ALLOC] = solve_alloc,
    [INST_FREE] = solve_free,
    [INST_LOAD_BATCH] = solve_load_batch,
    [INST_LABEL] = solve_label,
    [INST_REPORT] = solve_report,
    // [INST_SAVE_CHECKPOINT] = solve_alloc,  <- Checkpoint 4!
    // [INST_DELETE_CHECKPOINT] = solve_free, <- Checkpoint 4!
    [INST_UNKNOWN] = NULL // Default case for unsupported instructions
};

int solve_mem_operands(t_instruccion *inst, t_registros *regs, uint32_t *raw_logic_addr_out, uint32_t *size_out) {
    if (!inst || !regs || !raw_logic_addr_out || !size_out) {
        return -1;
    }

    nombre_inst inst_name;
    if (obt_nombre_inst(inst, &inst_name) == -1) {
        return -1;
    }

    t_mem_op_solver solver = solvers[inst_name];
    if (!solver) {
        return -1;
    }

    return solver(inst, regs, raw_logic_addr_out, size_out);
}