#include "iu.h"

#include <instruction/parser.h>
#include <memory/page_run_array.h>
#include <memory/page_lock_ownership.h>
#include <memory/phys_mem_workload.h>
#include <memory/solver.h>
#include <memory/training_register_address_index.h>

#include <stdint.h>

struct t_iu {
    t_mmu *mmu;             ///< Own mmu for translation.
    t_core_client *client;  ///< Shared channel for communication
};

// ============== INTERNAL HELPERS ================

static t_decode_result translate_single(
    t_iu *iu, 
    uint32_t logic_addr,
    const t_job_ctx *jctx, 
    t_decoded *decoded_out) {

    uint32_t phys_addr;
    t_page_result r = mmu_translate(
        iu->mmu,
        jctx->jid,
        logic_addr,
        &phys_addr
    );

    if (r != PAGE_OK) {
        if (r == PAGE_FAULT) return DECODE_PAGE_FAULT;
        return DECODE_ERROR;
    }
    t_page_run_array *runs = run_array_create();
    if (!runs) return DECODE_ERROR;
    decoded_out->page_runs = runs;
    decoded_out->pl_own = PAGE_LOCK_CORE_OWNS;
    t_page_run run = {.phys_addr = phys_addr, .length = 0};
    if (run_array_add(runs, run) != 0) return DECODE_ERROR;
    decoded_out->pl_own = PAGE_LOCK_CORE_OWNS;
    decoded_out->page_runs = runs;
    return DECODE_OK;
}

static t_decode_result translate_range(
    t_iu *iu,
    uint32_t logic_addr,
    uint32_t size,
    const t_job_ctx *jctx,
    t_decoded *decoded_out) {
    
    t_page_run_array *runs = run_array_create();
    uint32_t cur_laddr = logic_addr;
    uint64_t end_laddr = (uint64_t)logic_addr + size;
    if (!runs || end_laddr > (uint64_t)UINT32_MAX + 1) { run_array_destroy(runs); return DECODE_ERROR; }
    decoded_out->page_runs = runs;

    while (cur_laddr < end_laddr) {
        t_page_run run = {0};
        uint32_t remaining = end_laddr - cur_laddr;

        t_page_result r = mmu_translate_range(
            iu->mmu,
            jctx->jid,
            cur_laddr,
            remaining,
            &run
        );
        if (r != PAGE_OK) {
            if (r == PAGE_FAULT) return DECODE_PAGE_FAULT;
            return DECODE_ERROR;
        } 
        decoded_out->pl_own = PAGE_LOCK_CORE_OWNS;
        if (run_array_add(runs, run) != 0) return DECODE_ERROR;
        if (run.length == remaining) break;
        cur_laddr += run.length;
    }
    decoded_out->page_runs = runs;
    return DECODE_OK;
}

static t_decode_result translate_sparse(
    t_iu *iu, 
    t_logic_mem_workload lmwl,
    const t_job_ctx *jctx, 
    t_decoded *decoded_out) {
    
    for (int ai = 0; ai < MAX_TRAIN_REGS; ai++) {
        uint32_t address = lmwl.addrs.lav[ai];
        if ((uint64_t)address + 4 > (uint64_t)UINT32_MAX + 1) return DECODE_ERROR;
        uint32_t remaining = 4;
        decoded_out->pmwl.op[ai] = lmwl.op[ai];
        while (remaining) {
            t_page_run run;
            t_page_result r = mmu_translate_range(iu->mmu, jctx->jid, address, remaining, &run);
            if (r != PAGE_OK) return r == PAGE_FAULT ? DECODE_PAGE_FAULT : DECODE_ERROR;
            decoded_out->pl_own = PAGE_LOCK_CORE_OWNS;
            unsigned n = decoded_out->pmwl.fragment_count[ai]++;
            decoded_out->pmwl.fragments[ai][n] = run;
            if (!n) decoded_out->pmwl.addrs.pav[ai] = run.phys_addr;
            remaining -= run.length;
            address += run.length;
        }
    }
    return DECODE_OK;
}
// =============== PUBLIC METHODS ===============

t_iu *iu_create(t_mmu *mmu, t_core_client *client) {
    if (!mmu) return NULL;
    if (!client) return NULL;

    t_iu *iu = malloc(sizeof(t_iu));

    if (!iu) return NULL;
    iu->mmu = mmu;
    iu->client = client;

    return iu;
}

int iu_fetch(t_iu *iu,  const t_job_ctx *jctx, char **inst_str_out) {
    uint32_t pc;
	obtener_valor_registro(jctx->registros, REG_PC, &pc);

	char *inst_str = NULL;
	if (core_client_request_instruction(iu->client, jctx->jid, pc, &inst_str) != 0)
		return -1;
    if (!inst_str) return -1;

	*inst_str_out = inst_str;
    return 0;
}

t_decode_result iu_decode(
    t_iu *iu, 
    const char *inst_str, 
    const t_job_ctx *jctx, 
    t_decoded *decoded_out) {
    if (!iu) return DECODE_ERROR;
    if (!inst_str) return DECODE_ERROR;
    if (!jctx) return DECODE_ERROR;
    if (!decoded_out) return DECODE_ERROR;

    t_instruccion *inst = parse_instruction(inst_str);
    if (!inst) return DECODE_ERROR;

    decoded_out->inst = inst;

    t_mem_operands ops = {0};
    if (mem_operands_resolve(
        inst,
        jctx->registros,
        &ops
    ) != 0) return DECODE_ERROR;

    switch(ops.layout) {
        case MEM_ADDR_LAYOUT_NONE: {
            decoded_out->pl_own = PAGE_LOCK_NONE;
            return DECODE_OK;
        }
        case MEM_ADDR_LAYOUT_SINGLE: {
            return translate_single(iu, ops.logic_addr, jctx, decoded_out);
        }
        case MEM_ADDR_LAYOUT_RANGE: {
            return translate_range(iu, ops.logic_addr, ops.size, jctx, decoded_out);
        }
        case MEM_ADDR_LAYOUT_SPARSE: {
            return translate_sparse(iu, ops.lmw, jctx, decoded_out);
        }
        default:
            return DECODE_ERROR;   
    }
}

void iu_destroy(t_iu *iu) {
    if (!iu) return;
    if (iu->mmu) mmu_destroy(iu->mmu);
    free(iu);
}
