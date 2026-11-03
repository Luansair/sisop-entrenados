#include "mmu.h"
#include "page_table.h"

#include <utils/math.h>

#include <stdlib.h>

struct t_mmu {
    t_log *logger;
    t_core_client *client;
    uint32_t page_size;
};

t_mmu *mmu_create(t_core_client *client, uint32_t page_size, t_log *logger) {
    if (client == NULL || page_size == 0) return NULL;

    t_mmu *mmu = malloc(sizeof(t_mmu));
    if (!mmu) return NULL;

    mmu->client = client;
    mmu->page_size = page_size;

    mmu->logger = logger ? logger : NULL;

    return mmu;
}

void mmu_destroy(t_mmu *mmu) {
    if (mmu) {
        free(mmu);
    }
}

int mmu_page(
    t_mmu *mmu, 
    uint32_t logic_addr,
    t_paged_addr *paged_out) {
    if (mmu == NULL) return -1;
    if (paged_out == NULL) return -1;

    paged_out->n_page = logic_addr / mmu->page_size;
    paged_out->offset = logic_addr % mmu->page_size;

    return 0; 
}

int mmu_join(
    t_mmu *mmu, 
    uint32_t frame, 
    t_paged_addr paged_addr, 
    uint32_t *phys_addr_out) {
    if (phys_addr_out == NULL) return -1;

    uint32_t phys_addr = frame * mmu->page_size + paged_addr.offset;

    *phys_addr_out = phys_addr;

    return 0; 
}

t_page_result mmu_translate(
    t_mmu *mmu, 
    int jid, 
    uint32_t logic_addr, 
    uint32_t *phys_addr_out) {
    if (mmu == NULL) return PAGE_ERROR;
    if (phys_addr_out == NULL) return PAGE_ERROR;

    t_paged_addr paged_addr;
    if (mmu_page(mmu, logic_addr, &paged_addr) != 0) {
        return PAGE_ERROR;
    }

    uint32_t frame;
    t_page_result result = page_table_lookup(mmu->client, jid, paged_addr.n_page, &frame);
    if (result != PAGE_OK) {
        if (result == PAGE_FAULT && mmu->logger) {
            log_info(mmu->logger, "## JID: %d - Page Fault - Página: %d", jid, paged_addr.n_page);
        }
        return result;
    }

    uint32_t phys_addr;
    if (mmu_join(mmu, frame, paged_addr, &phys_addr) != 0) return PAGE_ERROR;

    *phys_addr_out = phys_addr;
    return PAGE_OK;
}

t_page_result mmu_translate_range(
    t_mmu *mmu,
    int jid,
    uint32_t logic_addr,
    uint32_t size,
    t_page_run *run_out) {
    if (!mmu) return PAGE_ERROR;
    if (!run_out) return PAGE_ERROR;

    t_paged_addr paged_addr;
    if (mmu_page(mmu, logic_addr, &paged_addr) != 0) return PAGE_ERROR;

    uint32_t frame;
    t_page_result result = page_table_lookup(mmu->client, jid, paged_addr.n_page, &frame);
    if (result != PAGE_OK) {
        if (result == PAGE_FAULT && mmu->logger) {
            log_info(mmu->logger, "## JID: %d - Page Fault - Página: %d", jid, paged_addr.n_page);
        }
        return result;
    }

    uint32_t phys_addr;
    if (mmu_join(mmu, frame, paged_addr, &phys_addr) != 0) return PAGE_ERROR;

    t_page_run run = {
        .phys_addr = phys_addr,
        .length = min_ui32(mmu->page_size - paged_addr.offset, size)
    };

    *run_out = run;
    return PAGE_OK;
}
