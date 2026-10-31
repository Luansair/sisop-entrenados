#ifndef CORE_UTILS_SOLVER_H
#define CORE_UTILS_SOLVER_H

#include <registros.h>
#include <instruction/instruccion.h>
#include <memory/logical_addresses.h>
#include <stdint.h>

/// @brief Determines what kind of translation has to be done.
typedef enum mem_operand_type {
    MEM_OP_NONE,    ///< The instruction doesn't have memory operands.
    MEM_OP_SINGLE,  ///< Single address operand.
    MEM_OP_RANGE,   ///< The operands are the base address and the size which represents a range.
    MEM_OP_TRAIN    ///< The operands are multiple logical addresses, one for each training register.
} mem_operand_type;

/**
 * Result of resolving the memory operands from the instruction's parameters.
 * Syscalls use the base_logic_addr and size which often they are translated
 * into one or more page_runs.
 * Training operations use only the array of logical addresses.
 */
typedef struct t_mem_operands {
    mem_operand_type kind;
    uint32_t base_logic_addr;   ///< For syscalls that requires address translation.
    uint32_t size;              ///< For syscalls that operates in a memory range.
    t_logic_addrs addrs;        ///< For training operations. Must be in order with the parameters.
} t_mem_operands;

/**
 * @brief Function declaration for solving memory operands.
 * It retrieves the raw logical address and size from the parameters of a given instruction and register context.
 */
typedef int (*t_mem_ops_resolver)(t_instruccion *inst, t_registros *regs, t_mem_operands *operands_out);

/// @brief Resolve the memory operands of the instruction if any.
/// @param inst Instruction to get the operands from.
/// @param regs Registers to get the values of the operands.
/// @param operands_out The resolved operands and the its type.
/// @return 0 on success, -1 on error.
int mem_operands_resolve(t_instruccion *inst, t_registros *regs, t_mem_operands *operands_out);

#endif // CORE_UTILS_SOLVER_H
