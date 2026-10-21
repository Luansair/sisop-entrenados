#ifndef CORE_MMU_H
#define CORE_MMU_H

#include <stdint.h>
#include "logical_addr.h"
#include "phys_mem_frame.h"
#include "core_client.h"
#include "page_result.h"

/**
 * Represents a Memory Management Unit (MMU) that handles the translation of logical memory addresses to physical memory addresses.
 * It uses a Core client to communicate with the Placa (memory) module for page table lookups.
 */
typedef struct t_mmu t_mmu;

// Creates a new MMU instance. It doesn't take ownership of the Core client.
t_mmu *mmu_create(t_core_client *client, uint32_t page_size);

// Destroys an MMU instance. It doesn't destroy the Core client.
void mmu_destroy(t_mmu *mmu);

/**
 * Splits a raw logical memory address into its page number and offset within the page.
 */
int mmu_split(
    t_mmu *mmu,
    uint32_t raw_log_addr,
    t_logical_addr *log_addr_out);

/**
* Joins a physical memory frame and a logical memory address into a physical memory segment.
 */
int mmu_join(
    t_mmu *mmu, 
    t_phys_mem_frame frame, 
    t_logical_addr log_addr, 
    uint32_t *phys_addr_out);

/**
 * Translates a raw logical memory address to a physical memory address.
 * @param c The Core module's client which connects with the Placa (memory) module.
 * @param jid The job ID.
 * @param raw_log_addr The raw logical memory address to translate.
 * @param page_size The size of each page in bytes.
 * @param phys_addr_out A pointer to the location where the resulting physical memory address will be stored.
 * @return The result of the translation.
 */
t_page_result mmu_translate(
    t_mmu *mmu, 
    int jid, 
    uint32_t raw_log_addr,
    uint32_t *phys_addr_out
);

#endif // CORE_MMU_H
