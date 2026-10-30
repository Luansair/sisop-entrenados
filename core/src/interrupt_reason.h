#ifndef CORE_INTERRUPT_REASON_H
#define CORE_INTERRUPT_REASON_H

///@brief Reason for execution interruption and job's context yield to the Scheduler.
/// Can be used for other scenarios as well, like error handling.
typedef enum t_motivo {
    REASON_EXIT,
    REASON_PAGE_FAULT,
    REASON_BLOCKING_SYSCALL,  ///< A blocking syscall is being executed.
    REASON_INTERRUPT,         ///< Interruption coming from Scheduler, like quantum's end.
    REASON_ERROR,             ///< Execution error ocurred, like invalid parameters.
    REASON_NONE,              ///< No reason, just continue execution.
    reason_count              ///< This is not a valid reason, just a count of reasons to check against for code validity.
} t_motivo;

#endif  // CORE_INTERRUPT_REASON_H
