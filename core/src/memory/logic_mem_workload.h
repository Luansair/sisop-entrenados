#ifndef CORE_MEMORY_LOGICAL_WORKLOAD
#define CORE_MEMORY_LOGICAL_WORKLOAD

#include <memory/logical_addresses.h>
#include <memory/mem_operation.h>

typedef struct t_logic_mem_workload {
    t_logic_addrs addrs;
    mem_op op[3];
} t_logic_mem_workload;

#endif  // CORE_MEMORY_LOGICAL_WORKLOAD
