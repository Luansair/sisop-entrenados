#ifndef CORE_MEM_PAGE_LOCK_OWNERSHIP
#define CORE_MEM_PAGE_LOCK_OWNERSHIP

/// @brief Describes who owns the locked pages and has to request
/// the Placa to unlock them, if any.
typedef enum t_page_lock_owner {
    PAGE_LOCK_NONE,        ///< No pages were locked.
    PAGE_LOCK_CORE_OWNS,   ///< Pages locked and the Core have to unlock.
    PAGE_LOCK_TRANSFERRED  ///< Pages locked but the Scheduler have to unlock.
} t_page_lock_owner;

#endif  // CORE_MEM_PAGE_LOCK_OWNERSHIP
