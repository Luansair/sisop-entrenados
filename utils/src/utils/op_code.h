#ifndef UTILS_OP_CODE_H
#define UTILS_OP_CODE_H

// Operation code: Determines the type of operation a package represents.
typedef enum op_code {
    OP_NONE = 0,
    
    OP_HANDSHAKE_REQ = 0x01,
    OP_HANDSHAKE_RES = 0x02,
    OP_MESSAGE       = 0x03,

    // ==== Scheduler -> Core ====

    OP_ASSIGN_JOB   = 0x10,
    OP_INTERRUPT    = 0x11,
    OP_SYSCALL_ACK  = 0x12, // Syscall acknowledgment from Scheduler.

    OP_RES_ALLOC = 0x13, // Response to an allocation request from the Scheduler.

    // ==== Core -> Scheduler ====

    OP_REQ_JOB          = 0x20,
    OP_NOTIFY_INTERRUPT = 0x21,
    OP_REQ_ALLOC        = 0x22,

    // ==== Core -> Placa ====
    OP_REQ_INST     = 0x30,
    OP_REQ_FRAME    = 0x31,

    // ==== Placa -> Core ====
    OP_RES_INST     = 0x40,
    OP_RES_FRAME    = 0x41,

    op_code_types  // Operation code limit. Always check against this.
} op_code;

#endif  // UTILS_OP_CODE_H