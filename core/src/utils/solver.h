#ifndef CORE_UTILS_SOLVER_H
#define CORE_UTILS_SOLVER_H

#include <stdint.h>
#include "../instruction/instruccion.h"
#include "../registros.h"

/**
 * Function declaration for solving memory operands.
 * It retrieves the raw logical address and size from the parameters of a given instruction and register context.
 */
typedef int (*t_mem_op_solver)(t_instruccion *inst, t_registros *regs, uint32_t *raw_logic_addr_out, uint32_t *size_out);

// Retrieves the raw logical address and size from the parameters of a given instruction and register context.
int solve_mem_operands(t_instruccion *inst, t_registros *regs, uint32_t *raw_logic_addr_out, uint32_t *size_out);

#endif // CORE_UTILS_SOLVER_H
