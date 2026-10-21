#ifndef CORE_EXECUTION_RESULT_H
#define CORE_EXECUTION_RESULT_H

#include "interrupt_reason.h"

typedef enum t_exec_status {
    EXEC_CONTINUE,  // Continue execution normally.
    EXEC_YIELD,     // Yield execution to the scheduler. The core should request a new job.
    EXEC_ERROR      // An error ocurred during execution.
} t_exec_status;

// Contains the status of the execution and the reason of interruption/yield (if any).
typedef struct t_exec_result {
    t_exec_status status;
    t_motivo reason;
} t_exec_result;

#endif  // CORE_EXECUTION_RESULT_H
