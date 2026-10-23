#include "mmu.h"
#include "page_table.h"
#include <stdlib.h>

struct t_mmu {
    t_core_client *client;
    uint32_t page_size;
};

t_mmu *mmu_create(t_core_client *client, uint32_t page_size) {
    if (client == NULL || page_size == 0) return NULL;

    t_mmu *mmu = malloc(sizeof(t_mmu));
    if (!mmu) return NULL;

    mmu->client = client;
    mmu->page_size = page_size;

    return mmu;
}

void mmu_destroy(t_mmu *mmu) {
    if (mmu) {
        free(mmu);
    }
}

int mmu_split(
    t_mmu *mmu, 
    uint32_t raw_log_addr,
    t_logical_addr *log_addr_out) {
    if (mmu == NULL) return -1;
    if (log_addr_out == NULL) return -1;

    log_addr_out->n_page = raw_log_addr / mmu->page_size;
    log_addr_out->offset = raw_log_addr % mmu->page_size;

    return 0; 
}

int mmu_join(
    t_mmu *mmu, 
    uint32_t frame, 
    t_logical_addr log_addr, 
    uint32_t *phys_addr_out) {
    if (phys_addr_out == NULL) return -1;

    uint32_t phys_addr = frame * mmu->page_size + log_addr.offset;

    *phys_addr_out = phys_addr;

    return 0; 
}

t_page_result mmu_translate(
    t_mmu *mmu, 
    int jid, 
    uint32_t raw_log_addr, 
    uint32_t *phys_addr_out) {
    if (mmu == NULL) return PAGE_ERROR;
    if (phys_addr_out == NULL) return PAGE_ERROR;

    t_logical_addr log_addr;
    if (mmu_split(mmu, raw_log_addr, &log_addr) != 0) {
        return PAGE_ERROR;
    }

    uint32_t frame;
    t_page_result result = page_table_lookup(mmu->client, jid, log_addr.n_page, &frame);
    if (result != PAGE_OK) return result;

    uint32_t phys_addr;
    if (mmu_join(mmu, frame, log_addr, &phys_addr) != 0) return PAGE_ERROR;

    *phys_addr_out = phys_addr;
    return PAGE_OK;
}
