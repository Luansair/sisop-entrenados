#include "core.h"

#include "job_ctx.h"
#include "iu.h"

#include "memory/mmu.h"
#include "memory/page_result.h"
#include "memory/page_run.h"
#include "memory/physical_addresses.h"
#include "memory/training_register_address_index.h"
#include "memory/page_lock_ownership.h"
#include "memory/phys_mem_workload.h"
#include "memory/logic_mem_workload.h"
#include "memory/solver.h"
#include "memory/page_run_array.h"

#include "instruction/parser.h"
#include "instruction/instruccion.h"

#include "execution/basic_executor.h"
#include "execution/syscall_executor.h"
#include "execution/training_executor.h"
#include "execution/execution_result.h"
#include "execution/execution_context.h"

#include <utils/math.h>

#include <stdlib.h>
#include <string.h>

struct t_core {
	t_job_ctx     current_job;
	t_iu 		  *iu;
	t_core_client *client;	  // For communication with other modules
	t_log 		  *logger;

	int id;	   // ID of the Core
	bool run;
	
};

// ========== Internal Functions ==========

/// Requests a new job from the scheduler and updates the core's context.
int core_request_job(t_core *core) {
	if (!core || !core->client) return -1;

	int new_jid;
	t_valores_reg new_ctx;
	if (core_client_request_job(core->client, &new_jid, &new_ctx) == -1)
		return -1;

	core->current_job.jid = new_jid;
	actualizar_registros(core->current_job.registros, &new_ctx);
	return 0;
}

// Gives the scheduler the current context and requests a new job.
int core_yield_to_scheduler(t_core *core, t_motivo motivo) {
    
	t_valores_reg ctx;
	obtener_valores_registros(core->current_job.registros, &ctx);
	if (core_client_notify_interrupt(core->client, core->current_job.jid, motivo, ctx) == -1)
		return -1;

	return core_request_job(core);
}

// Checks interrupts without blocking execution.
int core_has_interrupt(t_core *core, bool *has_interrupt) {
	return core_client_check_interrupt(core->client, has_interrupt);
}

int load_training_regs(t_core *core, t_decoded decoded) {
	for (int ai = 0; ai < MAX_TRAIN_REGS; ai++) {
		mem_op op = decoded.pmwl.op[ai];
		if (op != MEM_OP_READ && op != MEM_OP_RW) continue;

        uint32_t phys_addr = decoded.pmwl.addrs.pav[ai];
		uint32_t e_value;
		if (core_client_req_read_ui32(
		core->client, 
		core->current_job.jid,
		phys_addr,
		&e_value) != 0) return -1;

        log_info(core->logger, "## JID: %d - Acción: Lectura - Dirección Física: %d - Tamaño: %ld",
            core->current_job.jid, phys_addr, sizeof(phys_addr));
		if (setear_valor_registro(core->current_job.registros, REG_E1 + ai, e_value) != 0) return -1;
	}
	return 0;
}

int save_training_regs(t_core *core, t_decoded decoded) {
	for (int ai = 0; ai < MAX_TRAIN_REGS; ai++) {
		mem_op op = decoded.pmwl.op[ai];
		if (op != MEM_OP_WRITE && op != MEM_OP_RW) continue;

		uint32_t e_value;
		if (obtener_valor_registro(core->current_job.registros, REG_E1 + ai, &e_value) != 0) return -1;

		if (core_client_req_write_ui32(
		core->client, 
		core->current_job.jid,
		decoded.pmwl.addrs.pav[ai],
		e_value) != 0) return -1;
	}
	return 0;
}

// Change name and responsability to core_dispatcher. 
t_exec_result core_execute(t_core *core, t_decoded decoded) {
	if (!core) return error_result;
	if (!decoded.inst) return error_result;

	if (es_syscall(decoded.inst)) {
		return execute_syscall(decoded.inst, &(t_exec_ctx){
			.jid = core->current_job.jid,
			.registros = core->current_job.registros,
			.client = core->client,
			.page_runs = decoded.page_runs
		});
		
	} else if (es_training(decoded.inst)) {
		if (load_training_regs(core, decoded) != 0) return error_result;
		t_exec_result r = execute_training(decoded.inst, core->current_job.registros);
		if (r.status == EXEC_ERROR) return r;
		if (save_training_regs(core, decoded) != 0) return error_result;
		return r;

	} else if (execute_basic_inst(decoded.inst, core->current_job.registros) == -1) {
		return error_result;
	}

	return continue_result;
}

/// @brief Does the fetch, decode and execute of an instruction. 
/// Then checks interruptions from Sched.
static t_exec_result core_cycle_steps(t_core *core, t_page_lock_owner *pl_own) {
	*pl_own = PAGE_LOCK_NONE;

	char *inst_str = NULL;
	// Fetch the next instruction.
    uint32_t pc_log;
    obtener_valor_registro(core->current_job.registros, REG_PC, &pc_log);
    log_info(core->logger, "## JID: %d - FETCH - Program Counter: %d", core->current_job.jid, pc_log);
	if (iu_fetch(core->iu, &core->current_job, &inst_str)) {
		log_error(core->logger, "Failed to fetch instruction for JID: %d", core->current_job.jid);
		return error_result;
	}

	// Decode the instruction.
    // The decoded instruction has to be destroyed.
	t_decoded decoded = {0};
	t_decode_result dr = iu_decode(core->iu, inst_str, &core->current_job, &decoded);
	*pl_own = decoded.pl_own;
	if (dr != DECODE_OK) {
		decoded_destroy(&decoded);
		// Could define a "page_fault_result" because it is always the same...
		if (dr == DECODE_PAGE_FAULT) {
			return (t_exec_result) {.status = EXEC_YIELD, .reason = REASON_PAGE_FAULT};
		}
		return error_result;
	}
	
	// Execute the instruction
    log_info(core->logger, "## JID: %d - Ejecutando: %s", core->current_job.jid, inst_str);
	t_exec_result er = core_execute(core, decoded);
	if (er.status == EXEC_ERROR) {
        decoded_destroy(&decoded);
        log_error(core->logger, "## JID: %d - Error al ejecutar: %s", core->current_job.jid, inst_str);
		return error_result;
	}

	// Re check page lock ownership using the policy
	if (decoded.pl_own == PAGE_LOCK_CORE_OWNS &&
		inst_page_lock_policy(decoded.inst) == PL_POLICY_TRANSFERRED) {

		*pl_own = PAGE_LOCK_TRANSFERRED;
	}

	if (er.status == EXEC_YIELD) {
        decoded_destroy(&decoded);
        return er;
    }

	// Check for interrupts
	bool has_interrupt = false;
	if (core_has_interrupt(core, &has_interrupt) != 0) {
        decoded_destroy(&decoded);
        return error_result;
    }
    if (has_interrupt) {
        decoded_destroy(&decoded);
        log_info(core->logger, "## Interrupción recibida.");
        return (t_exec_result){.status = EXEC_YIELD, .reason = REASON_INTERRUPT};
    }
    decoded_destroy(&decoded);
	return er;
}

/// @brief Runs one full instruction cycle: steps, page lock resolution and cleanup.
static t_exec_result core_cycle(t_core *core) {
	if (!core) return error_result;

	t_page_lock_owner pl_own = PAGE_LOCK_NONE;
	t_exec_result r = core_cycle_steps(core, &pl_own);

	if (pl_own == PAGE_LOCK_CORE_OWNS) {
		core_client_req_unlock_pages(core->client, core->current_job.jid);
	}

	return r;
}

// ========== Public Functions ==========

t_core *core_create(
	int core_id, 
	t_log *logger, 
	t_core_client *client,
	uint32_t page_size) {
	if (!logger || !client) return NULL;
	if (page_size == 0) return NULL;

	t_core *core = malloc(sizeof(t_core));
	if (!core) return NULL;

	t_registros *regs = crear_registros();
	if (!regs) {
		free(core);
		return NULL;
	}

	t_mmu *mmu = mmu_create(client, page_size, logger);
	if (!mmu) {
		destruir_registros(regs);
		free(core);
		return NULL;
	}

	t_iu *iu = iu_create(mmu, client);
	if (!iu) {
		destruir_registros(regs);
		mmu_destroy(mmu);
		free(core);
		return NULL;
	}

	core->current_job.jid = -1;
	core->current_job.registros = regs;

	core->iu = iu;
	core->logger = logger;
	core->client = client;
	core->id = core_id;

	core->run = false;

	return core;
}

int core_run(t_core *core) {
	if (!core) return -1;

	if (core_request_job(core) == -1) {
		log_error(core->logger, "Failed to get starting job from Scheduler");
		return -1;
	}
	core->run = true;

    while (core->run) {
		t_exec_result r = core_cycle(core);

		switch (r.status) {
			case EXEC_CONTINUE: continue;
			case EXEC_YIELD:
				if (core_yield_to_scheduler(core, r.reason) == -1) {
					log_error(core->logger, "Failed to get new job from Scheduler.");
					return -1;
				}
				continue;
			case EXEC_ERROR:
				log_error(core->logger, "Execution error occurred. Stopping core.");
				return -1;
		}
	}
	return 0;
}

void core_stop(t_core *core) {
	if (!core) return;
	core->run = false;
}

void core_destroy(t_core *core) {
	if (!core) return;
	iu_destroy(core->iu);
	destruir_registros(core->current_job.registros);
	core_client_destroy(core->client);
	free(core);
}
