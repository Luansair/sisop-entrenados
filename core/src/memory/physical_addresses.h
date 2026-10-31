#ifndef CORE_MEMORY_PHYSICAL_ADDRESSES
#define CORE_MEMORY_PHYSICAL_ADDRESSES

/// @brief Fixed array of memory's physical addresses translated from logical addresses
/// used for training operations. It follows the order of the training registers.
typedef struct t_phys_addrs {
    uint32_t pav[3];   ///< Physical address value
} t_phys_addrs;

#endif  // CORE_MEMORY_PHYSICAL_ADDRESSES
