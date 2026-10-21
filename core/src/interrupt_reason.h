#ifndef CORE_INTERRUPT_REASON_H
#define CORE_INTERRUPT_REASON_H
/**
 * Reason for execution interruption and job context yield to the Scheduler.
 * Can be used for other scenarios as well, like error handling.
 */
typedef enum t_motivo {
    REASON_START,  // First time the core starts executing a job.
    REASON_EXIT,
    REASON_PAGE_FAULT,
    REASON_SYSCALL_BLOCK,
    REASON_INTERRUPT,
    REASON_ERROR, // Execution error ocurred, like invalid parameters.
    REASON_NONE,  // No reason, just continue execution.
    reason_count        // This is not a valid reason, just a count of reasons. Check against this.
} t_motivo;

#endif  // CORE_INTERRUPT_REASON_H
