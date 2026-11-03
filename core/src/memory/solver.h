#ifndef CORE_UTILS_SOLVER_H
#define CORE_UTILS_SOLVER_H

#include <registros.h>
#include <instruction/instruccion.h>
#include <memory/logical_addresses.h>
#include <memory/logic_mem_workload.h>
#include <stdint.h>

/// @brief Determines what kind of translation has to be done.
typedef enum mem_addr_layout {
    MEM_ADDR_LAYOUT_NONE,     ///< The instruction doesn't have memory operands.
    MEM_ADDR_LAYOUT_SINGLE,   ///< Single address operand.
    MEM_ADDR_LAYOUT_RANGE,    ///< The operands are the base address and the size which represents a range.
    MEM_ADDR_LAYOUT_SPARSE    ///< The operands are multiple logical addresses, one for each training register.
} mem_addr_layout;

/**
 * Result of resolving the memory operands from the instruction's parameters.
 * Syscalls use the logic_addr and size which often they are translated
 * into one or more page_runs.
 * Training operations use only the logical memory workload.
 */
typedef struct t_mem_operands {
    mem_addr_layout layout;
    uint32_t logic_addr;        ///< For syscalls that requires address translation.
    uint32_t size;              ///< For syscalls that operates in a memory range.
    t_logic_mem_workload lmw;   ///< Logical Memory Workload. Specifies sparse addresses and the memory operation. Used for training instructions.
} t_mem_operands;

/**
 * @brief Function declaration for solving memory operands.
 * It retrieves zero, one or multiple addresses depending of the instruction.
 * It also specify which address are for writing or reading for training instructions.
 */
typedef int (*t_mem_ops_resolver)(t_instruccion *inst, t_registros *regs, t_mem_operands *operands_out);

/// @brief Resolve the memory operands of the instruction if any.
/// @param inst Instruction to get the operands from.
/// @param regs Registers to get the values of the operands.
/// @param operands_out The resolved operands and the its type.
/// @return 0 on success, -1 on error.
int mem_operands_resolve(t_instruccion *inst, t_registros *regs, t_mem_operands *operands_out);

#endif // CORE_UTILS_SOLVER_H
