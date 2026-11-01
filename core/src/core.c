#include "core.h"

#include "memory/mmu.h"
#include "memory/page_result.h"
#include "memory/page_run.h"
#include "memory/physical_addresses.h"
#include "memory/training_register_address_index.h"
#include "memory/page_lock_ownership.h"
#include "memory/phys_mem_workload.h"
#include "memory/logic_mem_workload.h"

#include "instruction/parser.h"
#include "instruction/instruccion.h"

#include "execution/basic_executor.h"
#include "execution/syscall_executor.h"
#include "execution/training_executor.h"
#include "execution/execution_result.h"
#include "execution/execution_context.h"

#include "utils/solver.h"
#include "utils/page_run_array.h"

#include <utils/math.h>

#include <stdlib.h>
#include <string.h>

struct t_core {
	t_registros   	 *registros;
	t_mmu 		  	 *mmu;
	t_page_run_array *page_runs;  			 	// For syscalls that span multiple pages.
	t_instruccion 	 *current_instruction;      // Parsed instruction that will be executed.
	char 		  	 *current_instruction_str;  // Raw instruction string. Useful for logging
	t_core_client 	 *client;					// For communication with other modules
	t_log 		  	 *logger;

	int 	 	   id;		   	  // ID of the Core
	int 	 	   current_jid;   // ID of the Job being executed
	uint32_t 	   page_size;     // Received from placa after the handshake. Needed by the mmu.
	t_phys_mem_workload pmwl;	  // For training operations.
	t_page_lock_owner pl_own;     // Who is responsible of unlocking the pages.
	bool 	 run;
	
};

// ========== Internal Functions ==========

/// Cleans up the current instruction and resets the page runs array.
void core_cleanup(t_core *core) {
	if (!core) return;

	destruir_instruccion(core->current_instruction);
	core->current_instruction = NULL;

	if (core->current_instruction_str) {
		free(core->current_instruction_str);
		core->current_instruction_str = NULL;
	}
	run_array_clear(core->page_runs);
	memset(&core->pmwl, 0, sizeof(core->pmwl));
	core->pl_own = PAGE_LOCK_NONE;
}

/// Requests a new job from the scheduler and updates the core's context.
int core_request_job(t_core *core) {
	if (!core || !core->client) return -1;

	int new_jid;
	t_valores_reg new_ctx;
	if (core_client_request_job(core->client, &new_jid, &new_ctx) == -1)
		return -1;

	core->current_jid = new_jid;
	actualizar_registros(core->registros, &new_ctx);
	return 0;
}

// Gives the scheduler the current context and requests a new job.
int core_yield_to_scheduler(t_core *core, t_motivo motivo) {
    
	t_valores_reg ctx;
	obtener_valores_registros(core->registros, &ctx);
	if (core_client_notify_interrupt(core->client, core->current_jid, motivo, ctx) == -1)
		return -1;
	// core_client_unlock_pages(core->client, core->jid);
    
	return core_request_job(core);
}

// Checks interrupts without blocking execution.
int core_has_interrupt(t_core *core, bool *has_interrupt) {
	return core_client_check_interrupt(core->client, has_interrupt);
}

/// Gets the next instruction from the placa (memory) as a string.
/// The string is allocated and must be freed by the caller.
static int core_fetch_instruction(t_core *core) {
	uint32_t pc;
	obtener_valor_registro(core->registros, REG_PC, &pc);

	char *inst_str;
	if (core_client_request_instruction(core->client, core->current_jid, pc, &inst_str) == -1)
		return -1;

	core->current_instruction_str = inst_str;  

	return 0;
}


static t_exec_result translate_range(t_core *core, uint32_t blogical_addr, uint32_t size) {
	// Page run translation for memory operations that span multiple pages.
	uint32_t cur_logic_addr = blogical_addr;
	if (blogical_addr + size > UINT32_MAX) {
		log_error(core->logger, "Logical address overflow for instruction: %s", core->current_instruction_str);
		return error_result;
	}
	uint32_t end_logic_addr = blogical_addr + size;
	
	// Logical addresses are in contiguos pages (no jumping).
	while (cur_logic_addr < end_logic_addr) {
		uint32_t phys_addr;

		t_page_result page_result = mmu_translate(
			core->mmu,
			core->current_jid,
			cur_logic_addr,
			&phys_addr
		);
		if (page_result == PAGE_OK) {
			core->pl_own = PAGE_LOCK_CORE_OWNS;
		} else if (page_result == PAGE_FAULT) {
			return (t_exec_result){.status = EXEC_YIELD, .reason = REASON_PAGE_FAULT};
		} else return error_result;

		uint32_t offset = cur_logic_addr % core->page_size;
		uint32_t bytes_in_page = core->page_size - offset;
		uint32_t chunk = min_ui32(bytes_in_page, end_logic_addr - cur_logic_addr);

		t_page_run page_run = {
			.phys_addr = phys_addr,
			.length = chunk
		};

		if (run_array_add(core->page_runs, page_run) == -1) return error_result;
		cur_logic_addr += chunk;
	}
	return continue_result;
}

static t_exec_result translate_training_addrs(
	t_core *core, 
	t_logic_mem_workload *lmw) {
	
	t_phys_mem_workload pmwl = {0};

	int ai;  // Address index
	for (ai = 0; ai < MAX_TRAIN_REGS; ai++) {
		t_page_result r = mmu_translate(
			core->mmu, 
			core->current_jid, 
			lmw->addrs.lav[ai], 
			&pmwl.addrs.pav[ai]);
		
		if (r == PAGE_FAULT) return (t_exec_result){.status = EXEC_YIELD, .reason = REASON_PAGE_FAULT};
		if (r == PAGE_ERROR) return error_result;
		pmwl.op[ai] = lmw->op[ai];
	}
	
	core->pmwl = pmwl;
	return continue_result;
}

/// Decodes the current instruction and prepares it for execution.
/// If the instruction involves memory operations, it translates logical addresses to physical addresses.
/// The decoded instruction, array of page runs and physical addresses has to be cleared before the next instruction.
static t_exec_result core_decode(t_core *core) {
	if (!core || !core->current_instruction_str) return error_result;

	core->current_instruction = parse_instruction(core->current_instruction_str);
	if (!core->current_instruction) return error_result;

	t_mem_operands ops = {0};
	if (mem_operands_resolve(
		core->current_instruction,
		core->registros,
		&ops) != 0) 
		return error_result;

	switch (ops.layout) {
	case MEM_ADDR_LAYOUT_NONE: 
		return continue_result;

	case MEM_ADDR_LAYOUT_SINGLE: {
		uint32_t phys_addr;
		t_page_result r = mmu_translate(
			core->mmu, 
			core->current_jid, 
			ops.base_logic_addr, 
			&phys_addr);

		if (r == PAGE_FAULT) return (t_exec_result){EXEC_YIELD, REASON_PAGE_FAULT};
		if (r != PAGE_OK) return error_result;

		t_page_run run = {.phys_addr = phys_addr, .length = 0};
		run_array_add(core->page_runs, run);
		core->pl_own = PAGE_LOCK_CORE_OWNS;
		return continue_result;
	}

	case MEM_ADDR_LAYOUT_RANGE: {
		return translate_range(core, ops.base_logic_addr, ops.size);
	}
	
	case MEM_ADDR_LAYOUT_SPARSE: {
		return translate_training_addrs(core, &ops.lmw);
	}
	default:
		//log algo;
		return error_result;
	}
}

int load_training_regs(t_core *core) {
	for (int ai = 0; ai < MAX_TRAIN_REGS; ai++) {
		mem_op op = core->pmwl.op[ai];
		if (op != MEM_OP_READ || op != MEM_OP_RW) continue;

		uint32_t e_value;
		if (core_client_req_read_ui32(
		core->client, 
		core->current_jid,
		core->pmwl.addrs.pav[ai],
		&e_value) != 0) return -1;

		if (setear_valor_registro(core->registros, REG_E1 + ai, e_value) != 0) return -1;
	}
	return 0;
}

int save_training_regs(t_core *core) {
	for (int ai = 0; ai < MAX_TRAIN_REGS; ai++) {
		mem_op op = core->pmwl.op[ai];
		if (op != MEM_OP_WRITE || op != MEM_OP_RW) continue;

		uint32_t e_value;
		if (obtener_valor_registro(core->registros, REG_E1 + ai, &e_value) != 0) return -1;

		if (core_client_req_write_ui32(
		core->client, 
		core->current_jid,
		core->pmwl.addrs.pav[ai],
		e_value) != 0) return -1;
	}
	return 0;
}

// Change name and responsability to core_dispatcher. 
t_exec_result core_execute(t_core *core) {
	if (!core) return error_result;
	if (!core->current_instruction) return error_result;

	log_info(core->logger, "## JID: %d - Executing instruction: %s", core->current_jid, core->current_instruction_str);

	if (es_syscall(core->current_instruction)) {
		return execute_syscall(core->current_instruction, &(t_exec_ctx){
			.jid = core->current_jid,
			.registros = core->registros,
			.client = core->client,
			.page_runs = core->page_runs
		});
		
	} else if (es_training(core->current_instruction)) {
		if (load_training_regs(core) != 0) return error_result;
		t_exec_result r = execute_training(core->current_instruction, core->registros);
		if (r.status == EXEC_ERROR) return r;
		if (save_training_regs(core) != 0) return error_result;
		return r;

	} else if (execute_basic_inst(core->current_instruction, core->registros) == -1) {
		log_error(core->logger, "Execution error occurred for instruction: %s", core->current_instruction_str);
		return error_result;
	}

	return continue_result;
}

/// @brief Does the fetch, decode and execute of an instruction. 
/// Then checks interruptions from Sched.
static t_exec_result core_cycle_steps(t_core *core) {

	// Fetch the next instruction.
	if (core_fetch_instruction(core) == -1) {
		log_error(core->logger, "Failed to fetch instruction for JID: %d", core->current_jid);
		return error_result;
	}

	// Decode the instruction;
	t_exec_result dr = core_decode(core);
	if (dr.status != EXEC_CONTINUE) return dr;

	// Execute the instruction
	t_exec_result er = core_execute(core);
	if (er.status == EXEC_ERROR) return error_result;

	// Re check page lock ownership using the policy
	if (inst_page_lock_policy(core->current_instruction) == PL_POLICY_TRANSFERRED) {
		core->pl_own = PAGE_LOCK_TRANSFERRED;
	}

	if (er.status == EXEC_YIELD) return er;

	// Check for interrupts
	bool has_interrupt = false;
	if (core_has_interrupt(core, &has_interrupt) != 0) return error_result;
	if (has_interrupt) return (t_exec_result){.status = EXEC_YIELD, .reason = REASON_INTERRUPT};

	return er;
}

/// @brief Runs one full instruction cycle: steps, page lock resolution and cleanup.
static t_exec_result core_cycle(t_core *core) {
	if (!core) return error_result;

	t_exec_result r = core_cycle_steps(core);

	if (core->pl_own == PAGE_LOCK_CORE_OWNS) {
		core_client_req_unlock_pages(core->client, core->current_jid);
	}
	// Clean up before the next cycle.
	core_cleanup(core);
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

	core->registros = crear_registros();
	if (!core->registros) {
		free(core);
		return NULL;
	}

	core->page_runs = run_array_create();
	if (!core->page_runs) {
		destruir_registros(core->registros);
		free(core);
		return NULL;
	}

	core->page_size = page_size;
	core->mmu = mmu_create(client, page_size);
	if (!core->mmu) {
		destruir_registros(core->registros);
		run_array_destroy(core->page_runs);
		free(core);
		return NULL;
	}

	memset(&core->pmwl, 0, sizeof(core->pmwl));
	core->logger = logger;
	core->client = client;
	core->id = core_id;
	core->current_jid = -1;
	core->current_instruction = NULL;
	core->current_instruction_str = NULL;
	core->pl_own = PAGE_LOCK_NONE;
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
	mmu_destroy(core->mmu);
	run_array_destroy(core->page_runs);
	destruir_registros(core->registros);
	core_client_destroy(core->client);
	core_cleanup(core);
	free(core);
}
