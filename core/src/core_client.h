#ifndef ENTRENADOS_CORE_CLIENT_H
#define ENTRENADOS_CORE_CLIENT_H

#include <stdint.h>
#include <utils/connection.h>
#include "registros.h"
#include "instruccion.h"
#include "interrupt_reason.h"
#include "frame.h"
#include "page_result.h"

// Handles the communication between the core and the scheduler or placa (memory).
typedef struct t_core_client t_core_client;

// Creates a new core client.
t_core_client *core_client_create(uint8_t core_id, t_connection *conn_sched, t_connection *conn_placa);
void core_client_destroy(t_core_client *client);

// ========= Scheduler Communication Protocol =========

// Sends a request to the scheduler for a new job and receives it.
int core_client_request_job(
    t_core_client *client, 
    int *jid_out, 
    t_valores_reg *ctx_out
);

// Sends the context and the reason of interruption to the scheduler.
int core_client_notify_interrupt(
    t_core_client *client, 
    int jid,
    t_motivo motivo, 
    t_valores_reg ctx
);

/**
 * Request the physical memory frame associated with a specific page number for a given job ID.
 * @param client The Core module's client which connects with the Placa (memory) module.
 * @param jid The job ID.
 * @param page_number The page number for which to request the physical memory frame.
 * @param frame_out The physical memory frame associated with the page, if found.
 * @param result_out The result of the request.
 */
int core_client_request_page_frame(
    t_core_client *client, 
    int jid, 
    uint32_t page_number,
    t_page_result *result_out, 
    t_frame *frame_out
);


/// Request an allocation of the given 'size' from the Scheduler.
int core_client_req_alloc(
    t_core_client *client, 
    int jid, 
    uint32_t size
);

/// Waits for the Scheduler to respond with the allocated logical address for the previous allocation request.
int core_client_wait_alloc_addr(t_core_client *client, uint32_t *addr_out);

int core_client_check_interrupt(t_core_client *client, bool *has_interrupt);

// ========= Placa Communication Protocol =========

/// @brief Requests an instruction from the Placa (memory) module for a specific job ID and program counter (PC). 
///        The caller is responsible for freeing the memory allocated for the instruction string.
/// @param client The Core client which connects with the Placa.
/// @param jid The job ID.
/// @param pc The program counter to fetch the instruction for.
/// @param inst_out A pointer to a string where the requested instruction will be stored.
/// @return 0 on success, -1 on failure. 
int core_client_request_instruction(
    t_core_client *client, 
    int jid,
    uint32_t pc, 
    char **inst_out
);

#endif // ENTRENADOS_CORE_CLIENT_H