#ifndef CORE_MEMORY_LOGICAL_ADDRESSES
#define CORE_MEMORY_LOGICAL_ADDRESSES

/// @brief Fixed array of logical addresses resolved from 
/// a training instruction operands.
typedef struct t_logic_addrs {
    uint32_t lav[3];  ///< Logical address value
} t_logic_addrs;

#endif  // CORE_MEMORY_LOGICAL_ADDRESSES