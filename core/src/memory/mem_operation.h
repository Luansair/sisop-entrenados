#ifndef CORE_MEMORY_OPERATION
#define CORE_MEMORY_OPERATION

/// @brief Name of the memory operation.
typedef enum mem_op {
    MEM_OP_NONE,
    MEM_OP_READ,
    MEM_OP_WRITE,  
    MEM_OP_RW,     ///< Read and write operation.
} mem_op;

#endif  // CORE_MEMORY_OPERATION