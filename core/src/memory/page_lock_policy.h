#ifndef CORE_MEM_PAGE_LOCK_POLICY
#define CORE_MEM_PAGE_LOCK_POLICY

/// @brief Defines who is responsable of unlocking the pages locked by
/// the current instruction, if any.
typedef enum t_page_lock_policy {
    PL_POLICY_NONE,        ///< No unlocking is required.
    PL_POLICY_CORE_OWNS,   ///< The Core has the responsability of unlocking the pages.
    PL_POLICY_TRANSFERRED  ///< The responsability is transferred to another module.
} t_page_lock_policy;

#endif  // CORE_MEM_PAGE_LOCK_POLICY
