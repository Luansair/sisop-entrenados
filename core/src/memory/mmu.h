#ifndef CORE_MMU_H
#define CORE_MMU_H

#include <stdint.h>
#include <memory/paged_addr.h>
#include <memory/page_run.h>

#include "../client/core_client.h"
#include "page_result.h"

#include <commons/log.h>
/**
 * Represents a Memory Management Unit (MMU) that handles the translation of logical memory addresses to physical memory addresses.
 * It uses a Core client to communicate with the Placa (memory) module for page table lookups.
 */
typedef struct t_mmu t_mmu;

// Creates a new MMU instance. It doesn't take ownership of the Core client.
t_mmu *mmu_create(t_core_client *client, uint32_t page_size, t_log *logger);

// Destroys an MMU instance. It doesn't destroy the Core client.
void mmu_destroy(t_mmu *mmu);

/**
 * Splits a raw logical memory address into its page number and offset within the page.
 */
int mmu_page(
    t_mmu *mmu,
    uint32_t logic_addr,
    t_paged_addr *paged_out);

/**
* Joins a physical memory frame and a paginated logical memory address into a physical memory.
 */
int mmu_join(
    t_mmu *mmu, 
    uint32_t frame, 
    t_paged_addr paged_addr, 
    uint32_t *phys_addr_out);

/**
 * Translates a raw logical memory address to a physical memory address.
 * @param c The Core module's client which connects with the Placa (memory) module.
 * @param jid The job ID.
 * @param logic_addr The raw logical memory address to translate.
 * @param page_size The size of each page in bytes.
 * @param phys_addr_out A pointer to the location where the resulting physical memory address will be stored.
 * @return The result of the translation.
 */
t_page_result mmu_translate(
    t_mmu *mmu, 
    int jid, 
    uint32_t logic_addr,
    uint32_t *phys_addr_out
);

// IMPORTANT: Know that, if this fails because of PAGE FAULT, it will be
// only for one page run. Avoid making this method create multiple page runs
// because if one fails it is impossible to know if it is the first 
// (which wont require a page unlock) or not (which requires page unlock).
// Otherwise the mmu will have to also handle the unlock ownership and return it
// somehow...

// To translate the entire range, multiple calls of this method may be needed.
t_page_result mmu_translate_range(
    t_mmu *mmu,
    int jid,
    uint32_t logic_addr,
    uint32_t size,
    t_page_run *run_out
);

#endif // CORE_MMU_H
