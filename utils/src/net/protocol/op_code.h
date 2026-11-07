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
    OP_INTERRUPT    = 0x11,  ///< Forced interruption, like evacuation for quantum end. 

    OP_RES_ALLOC    = 0x12,  ///< Response to an allocation request from the Scheduler.
    OP_FREE_ACK     = 0x13,  ///< Acknowledgment of the free operation from the Scheduler

    // ==== Core -> Scheduler ====

    OP_REQ_JOB               = 0x20,
    OP_NOTIFY_INTERRUPT      = 0x21,  ///< Interruption notification from Core to Scheduler. Can be for various reasons.
    OP_REQ_ALLOC             = 0x22,
    OP_REQ_FREE              = 0x23,
    OP_REQ_LOAD_BATCH        = 0x24,
    OP_REQ_LABEL             = 0x25,
    OP_REQ_REPORT            = 0x26,
    OP_REQ_SAVE_CHECKPOINT   = 0x27,
    OP_REQ_LOAD_CHECKPOINT   = 0x28,
    OP_REQ_DELETE_CHECKPOINT = 0x29,
    OP_REQ_INIT_JOB          = 0x2A,

    // ==== Core -> Placa ====
    OP_REQ_PAGE_SIZE = 0x30,  ///< Request to get the page size from Placa.
    OP_REQ_INST      = 0x31,
    OP_REQ_FRAME     = 0x32,
    OP_REQ_READ      = 0x33,  ///< Request to read n bytes form an address.
    OP_REQ_WRITE     = 0x34,  ///< Request to write n bytes from an address.
    OP_REQ_UNLOCK_PAGES = 0x35,

    // ==== Placa -> Core ====
    OP_RES_PAGE_SIZE = 0x40,  ///< Response with page size from Placa.
    OP_RES_INST      = 0x41,
    OP_RES_FRAME     = 0x42,
    OP_RES_READ      = 0x43,  ///< Response with the n bytes read from an address

    op_code_types  ///< Operation code limit used to check that the code is valid.
} op_code;

#endif  // UTILS_OP_CODE_H