#ifndef CORE_DECODED
#define CORE_DECODED

#include <instruction/instruccion.h>
#include <memory/page_run_array.h>
#include <memory/phys_mem_workload.h>
#include <memory/page_lock_ownership.h>

/// @brief Result of decoding an instruction.
typedef struct t_decoded {
    t_instruccion *inst;
    t_page_run_array *page_runs;
    t_phys_mem_workload pmwl;
    t_page_lock_owner pl_own;
} t_decoded;

/// @brief Cleans any internal allocated resources the decoded instruction has.
/// @param decoded The decoded structure.
void decoded_destroy(t_decoded *decoded);

#endif  // CORE_DECODED
