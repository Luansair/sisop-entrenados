#ifndef CORE_MEMORY_PHYSICAL_WORKLOAD
#define CORE_MEMORY_PHYSICAL_WORKLOAD

#include <memory/physical_addresses.h>
#include <memory/mem_operation.h>
#include <memory/page_run.h>

typedef struct t_phys_mem_workload {
    t_phys_addrs addrs;
    mem_op op[3];
    t_page_run fragments[3][4];
    unsigned fragment_count[3];
} t_phys_mem_workload;

#endif  // CORE_MEMORY_PHYSICAL_WORKLOAD
