#include "core.h"
#include "decodificador.h"
#include "runner.h"


struct t_core {
	int id;
	t_registros *registros;
	bool run;

	int jid;
	t_instruction *current_instruction;
	char *current_instruction_str;  // For logging :/
	
	t_core_client *client;
	t_log *logger;
}

// ========== Internal Functions ==========

// Gives the scheduler the current context and requests a new job.
static int core_yield_to_scheduler(t_core *core, t_motivo motivo) {
    
	// If the core has a job, return the context to the scheduler.
	if (motivo != REASON_START) {
		t_valores_reg ctx;
    	obtener_valores_registros(core->registros, &ctx);
    	core_client_notify_interrupt(core->client, core->jid, ctx, motivo);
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
	core->current_instruction = decodificar_instruccion(inst_str);

	return 0;
}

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
			return EXEC_YIELD;
		}
		return EXEC_OK;
	}

	if (ejecutar_instruccion(core->current_instruction, core->registros) == -1) {
		log_error(core->logger, "Execution error occurred for instruction: %s", core->current_instruction_str);
		return EXEC_ERROR;
	}
	return EXEC_OK;
}

static t_exec_result core_cycle(t_core *core) {
	if (!core) return EXEC_ERROR;

	// Fetch the next instruction.
	if (core_fetch_instruction(core) == -1) {
		log_error(core->logger, "Failed to fetch instruction for JID: %d", core->jid);
		return EXEC_ERROR;
	}

	// Execute the instruction.
	t_exec_result exec_result = core_execute(core);

	// Clean up the current instruction.
	destruir_instruccion(core->current_instruction);
	core->current_instruction = NULL;
	free(core->current_instruction_str);
	core->current_instruction_str = NULL;

	// Check for interrupts.
	if (core_has_interrupt(core)) {
		log_info(core->logger, "## JID: %d - Interrupt received", core->jid);
		return EXEC_YIELD;
	}

	return exec_result;
}

// ========== Public Functions ==========

t_core *core_create(int core_id, t_log *logger, t_core_client *client) {
	if (!logger || !client) return NULL;

	t_core *core = malloc(sizeof(t_core));
	if (!core) return NULL;

	core->registros = registros_create();
	if (!core->registros) {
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

		switch (r) {
			case EXEC_OK: continue;
			case EXEC_YIELD:
			case EXEC_EXIT:
				if (core_request_new_job(core, r == EXEC_EXIT ? REASON_EXIT : REASON_YIELD) == -1) {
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

	registros_destroy(core->registros);
	core_client_destroy(core->client);
	destruir_instruccion(core->current_instruction);
	free(core->current_instruction_str);
	free(core);
}
