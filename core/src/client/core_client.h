#ifndef ENTRENADOS_CORE_CLIENT_H
#define ENTRENADOS_CORE_CLIENT_H

#include <registros.h>
#include <interrupt_reason.h>

#include <memory/page_result.h>
#include <instruction/instruccion.h>
#include <net/socket/connection.h>
#include <memory/page_run_array.h>

#include <stdint.h>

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
 * @param frame_out The frame number where the page is located, if found.
 * @param result_out The result of the page request. Could be PAGE_OK or PAGE_FAULT.
 */
int core_client_request_page_frame(
    t_core_client *client, 
    int jid, 
    uint32_t page_number,
    t_page_result *result_out, 
    uint32_t *frame_out
);


/// Request an allocation of the given 'size' from the Scheduler.
int core_client_request_alloc(
    t_core_client *client, 
    int jid, 
    uint32_t size
);

/// Waits for the Scheduler to respond with the allocated logical address for the previous allocation request.
int core_client_wait_alloc_addr(t_core_client *client, uint32_t *addr_out);

int core_client_request_free(
    t_core_client *client,
    int jid,
    uint32_t logic_addr
);

int core_client_wait_free_ack(
    t_core_client *client
);

int core_client_request_load_batch(
    t_core_client *client,
    char *file_name,
    uint32_t size,
    t_page_run_array *runs
);

int core_client_request_label(
    t_core_client *client,
    uint32_t size,
    t_page_run_array *runs
);

int core_client_request_report(
    t_core_client *client,
    uint32_t size,
    t_page_run_array *runs
);

int core_client_request_save_checkpoint(
    t_core_client *client,
    char *checkpoint_name,
    uint32_t size,
    t_page_run_array *runs
);

int core_client_request_load_checkpoint(
    t_core_client *client,
    char *checkpoint_name,
    uint32_t size,
    t_page_run_array *runs
);

int core_client_request_delete_checkpoint(
    t_core_client *client,
    char *checkpoint_name
);

int core_client_request_init_job(
    t_core_client *client,
    char *job_name
);

/// Checks if the scheduler has sent an interrupt signal to the core.
/// Any package sent by the scheduler at this point (asyncronous) has to be an interruption signal.
/// @return 0 on success meaning it didn't receive anything or it received an interrupt. -1 on error 
/// which can happen if the package received is not an interrupt signal or by passing invalid arguments.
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

/// @brief Request the Placa to unlock the pages of the Job
/// @param client The Core Client connected to the Placa
/// @param jid The Job to unlock the pages for
/// @return 0 on succes, -1 on failure
/// @note This function doesn't expect nor wait for a response from the Placa.
int core_client_req_unlock_pages(t_core_client *client, int jid);

/// @brief Request the placa to read exactly 4 bytes. In the network this is
/// equivalent of reading an ui32 number since every number is treated as an unsigned type.
/// @param client The Core Client connected to the Placa
/// @param jid From which Job is the memory to read to.
/// @param phys_addr The phyisical address of the job's memory to start reading
/// @param value_out The value read from the job's memory (4 bytes)
/// @return 0 on success, -1 on error.
/// @note This function waits a response from the Placa (the value read).
int core_client_req_read_ui32( 
    t_core_client *client,
    int jid,
    uint32_t phys_addr,
    uint32_t *value_out
);

/// @brief Request the placa to write exactly 4 bytes. In the network this is
/// equivalent of writing an ui32 number since every number is treated as an unsigned type.
/// @param client The Core Client connected to the Placa
/// @param jid From which Job is the memory to write to.
/// @param phys_addr The phyisical address of the job's memory to start writing
/// @param value The value to write to the job's memory (4 bytes)
/// @return 0 on success, -1 on error.
/// @note This function doesn't expect nor wait for a response from the Placa.
int core_client_req_write_ui32(
    t_core_client *client,
    int jid,
    uint32_t phys_addr,
    uint32_t value
);

int core_client_transfer(t_core_client *client, int jid, uint32_t address, uint32_t size, void *data, bool writing);
#endif // ENTRENADOS_CORE_CLIENT_H
