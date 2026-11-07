#ifndef CORE_TRAINING_REGISTER_ADDRESS_INDEX
#define CORE_TRAINING_REGISTER_ADDRESS_INDEX

/// @brief Training register's address index. It is to access the logical or physical address 
/// from a fixed array.
typedef enum train_reg_addr_idx {
    REG_E1_ADDR,
    REG_E2_ADDR,
    REG_E3_ADDR,
    MAX_TRAIN_REGS  ///< Amount of training registers that need address translation.
} train_reg_addr_idx;

#endif  // CORE_TRAINING_REGISTER_ADDRESS_INDEX
