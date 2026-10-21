#include "core.h"
#include "mmu.h"
#include "parser.h"
#include "instruccion.h"
#include "basic_executor.h"
#include "execution_result.h"
#include "execution_context.h"
#include "page_result.h"
#include "page_run.h"
#include "logical_addr.h"
#include <core/solver.h>
#include <utils/math.h>

#include <stdlib.h>

struct t_core {
	int id;
	t_registros *registros;
	t_mmu *mmu;
	bool run;

	int jid;
	t_instruccion *current_instruction;
	char *current_instruction_str;  // For logging :/

	uint32_t page_size;  // Received from placa after the handshake.
	t_page_run_array *page_runs;  // For memory operations that span multiple pages.
	
	t_core_client *client;
	t_log *logger;
};

// ========== Internal Functions ==========

// Gives the scheduler the current context and requests a new job.
static int core_yield_to_scheduler(t_core *core, t_motivo motivo) {
    
	// If the core has a job, return the context to the scheduler.
	if (motivo != REASON_START) {
		t_valores_reg ctx;
    	obtener_valores_registros(core->registros, &ctx);
    	core_client_notify_interrupt(core->client, core->jid, motivo, ctx);
	}
    // core_client_unlock_pages(core->client, core->jid);

	// Request a new job.
    int new_jid;
    t_valores_reg new_ctx;
    if (core_client_request_job(core->client, &new_jid, &new_ctx) == -1)
        return -1;

	// Update the context.
    core->jid = new_jid;
    actualizar_registros(core->registros, &new_ctx);
    return 0;
}

// Checks interrupts without blocking execution.
static bool core_has_interrupt(t_core *core) {
	return core_client_poll_interrupt(core->client);
}

// Gets the next instruction from the placa (memory) and decodes it.
static int core_fetch_instruction(t_core *core) {
	uint32_t pc;
	obtener_valor_registro(core->registros, REG_PC, &pc);

	char *inst_str;
	if (core_client_request_instruction(core->client, core->jid, pc, &inst_str) == -1)
		return -1;

	core->current_instruction_str = inst_str;  

	return 0;
}

static int core_decode(t_core *core) {
	if (!core || !core->current_instruction_str) return -1;

	core->current_instruction = parse_instruction(core->current_instruction_str);
	if (!core->current_instruction) return -1;

	if (inst_needs_addr_translation(core->current_instruction)) {
		uint32_t raw_logic_addr;
		uint32_t size;
		if (solve_mem_operands(
			core->current_instruction, 
			core->registros, 
			&raw_logic_addr, 
			&size) == -1
		) return -1;

		uint32_t cur_logic_addr = raw_logic_addr;
		uint32_t end_logic_addr = raw_logic_addr + size;
		
		// Logical addresses are in contiguos pages (no jumping).
		do {
			uint32_t phys_addr;

			t_page_result page_result = mmu_translate(
				core->mmu,
				core->jid,
				cur_logic_addr,
				&phys_addr
			);

			if (page_result == PAGE_FAULT) {
				log_info(core->logger, "## JID: %d - Page fault at logical address: 0x%X", core->jid, cur_logic_addr);
				// Send PAGE FAULT to scheduler then continue.
			} else if (page_result == PAGE_ERROR) {
				log_error(core->logger, "## JID: %d - MMU translation error for logical address: 0x%X", core->jid, cur_logic_addr);
				return EXEC_ERROR;
			}
			uint32_t offset = cur_logic_addr % core->page_size;
			uint32_t bytes_in_page = core->page_size - offset;
			uint32_t chunk = min_ui32(bytes_in_page, end_logic_addr - cur_logic_addr);

			t_page_run page_run = {
				.phys_addr = phys_addr,
				.length = chunk
			};

			run_array_add(core->page_runs, page_run);
			cur_logic_addr += chunk;
		} while (cur_logic_addr < end_logic_addr);
	}
	return 0;
}

// Change name and responsability to core_dispatcher. 
static t_exec_result core_execute(t_core *core) {
	if (!core) return EXEC_ERROR;
	if (!core->current_instruction) return EXEC_ERROR;

	log_info(core->logger, "## JID: %d - Executing instruction: %s", core->jid, core->current_instruction_str);

	if (es_syscall(core->current_instruction)) {
		log_info(core->logger, "## JID: %d - Instruction is a syscall", core->jid);
		if (core_client_send_syscall(core->client, core->jid, core->current_instruction) == -1) {
			log_error(core->logger, "Failed to send syscall to Scheduler for JID: %d", core->jid);
			return EXEC_ERROR;
		}
		if (es_syscall_bloqueante(core->current_instruction)) {
			log_info(core->logger, "## JID: %d - Syscall is blocking, yielding to scheduler", core->jid);
			return (t_exec_result){.status = EXEC_YIELD, .reason = REASON_SYSCALL_BLOCK};
		}
		return (t_exec_result){.status = EXEC_CONTINUE, .reason = REASON_NONE};
	}

	if (ejecutar_instruccion(core->current_instruction, core->registros) == -1) {
		log_error(core->logger, "Execution error occurred for instruction: %s", core->current_instruction_str);
		return EXEC_ERROR;
	}
	return EXEC_CONTINUE;
}

static t_exec_result core_cycle(t_core *core) {
	if (!core) return (t_exec_result){.status = EXEC_ERROR, .reason = REASON_ERROR};

	// Fetch the next instruction.
	if (core_fetch_instruction(core) == -1) {
		log_error(core->logger, "Failed to fetch instruction for JID: %d", core->jid);
		return (t_exec_result){.status = EXEC_ERROR, .reason = REASON_ERROR};
	}

	// Decode the instruction.
	if (core_decode(core) == -1) {
		log_error(core->logger, "Failed to decode instruction: %s for JID: %d", core->current_instruction_str, core->jid);
		return (t_exec_result){.status = EXEC_ERROR, .reason = REASON_ERROR};
	}

	// Execute the instruction.
	t_exec_result exec_result = core_execute(core);

	// Should return if exec result is not EXEC_CONTINUE.
	// Inst cleanup could be outside to avoid repeating code. Or define a function for it.

	// Check for interrupts.
	if (core_has_interrupt(core)) {
		log_info(core->logger, "## JID: %d - Interrupt received", core->jid);
		return (t_exec_result){.status = EXEC_YIELD, .reason = REASON_INTERRUPT};
	}

	// Clean up the current instruction.
	destruir_instruccion(core->current_instruction);
	core->current_instruction = NULL;
	free(core->current_instruction_str);
	core->current_instruction_str = NULL;

	return exec_result;
}

// ========== Public Functions ==========

t_core *core_create(
	int core_id, 
	t_log *logger, 
	t_core_client *client,
	uint32_t page_size) {
	if (!logger || !client) return NULL;

	t_core *core = malloc(sizeof(t_core));
	if (!core) return NULL;

	core->registros = crear_registros();
	if (!core->registros) {
		free(core);
		return NULL;
	}

	core->page_runs = run_array_create();
	if (!core->page_runs) {
		registros_destroy(core->registros);
		free(core);
		return NULL;
	}

	core->page_size = page_size;
	core->mmu = mmu_create(client, page_size);  // Using the provided page size.
	if (!core->mmu) {
		destruir_registros(core->registros);
		run_array_destroy(core->page_runs);
		free(core);
		return NULL;
	}

	core->client = client;

	core->id = core_id;
	core->jid = -1;
	core->current_instruction = NULL;
	core->current_instruction_str = NULL;
	core->logger = logger;
	core->run = false;

	return core;
}

int core_run(t_core *core) {
	if (!core) return -1;

	if (core_yield_to_scheduler(core, REASON_START) == -1) {
		log_error(core->logger, "Failed to get starting job from Scheduler");
		return -1;
	}
	core->run = true;

    while (core->run) {
		t_exec_result r = core_cycle(core);

		switch (r.status) {
			case EXEC_CONTINUE: continue;
			case EXEC_YIELD:
			case EXEC_EXIT:
				if (core_yield_to_scheduler(core, r.status == EXEC_EXIT ? REASON_EXIT : r.reason) == -1) {
					log_error(core->logger, "Failed to get new job from Scheduler");
					return -1;
				}
				continue;
			case EXEC_ERROR:
				log_error(core->logger, "Execution error occurred");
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
	run_array_destroy(core->page_runs);
	registros_destroy(core->registros);
	core_client_destroy(core->client);
	destruir_instruccion(core->current_instruction);
	free(core->current_instruction_str);
	free(core);
}
