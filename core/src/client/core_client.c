#include "core_client.h"

#include <stdlib.h>
#include <utils/core_compat.h>

struct t_core_client {
    t_connection *conn_sched;
    t_connection *conn_placa;
    uint8_t core_id;
    uint32_t current_jid;
    uint32_t fault_page;
};

// ========= Internal Helper Functions =========

/// @brief Translates a run array to [phys_addr;size] pairs and issues the syscall request.
static int shared_syscall(t_core_client *c, int type, const char *name,
                          uint32_t size, const t_page_run_array *runs) {
    size_t n = runs ? run_array_size(runs) : 0;
    uint32_t *pairs = n ? malloc(n * 2 * sizeof(uint32_t)) : NULL;
    if (n && !pairs) return -1;
    for (size_t i = 0; i < n; i++) {
        t_page_run r;
        if (run_array_get(runs, i, &r) != 0) { free(pairs); return -1; }
        pairs[2*i] = r.phys_addr; pairs[2*i+1] = r.length;
    }
    lc_request(connection_fd(c->conn_sched), c->current_jid, type, name, size, pairs, (int)n);
    free(pairs);
    return 0;
}

// ========= Public API =========

t_core_client *core_client_create(uint8_t core_id ,t_connection *conn_sched, t_connection *conn_placa) {
    if(!conn_sched || !conn_placa) return NULL;

    t_core_client *client = malloc(sizeof(t_core_client));
    if(!client) return NULL;

    client->conn_sched = conn_sched;
    client->conn_placa = conn_placa;
    client->core_id = core_id;
    client->current_jid = 0;
    client->fault_page = 0;
    return client;
}

void core_client_destroy(t_core_client *client) {
    if(!client) return;

    connection_destroy(client->conn_sched);
    connection_destroy(client->conn_placa);
    free(client);
}

// ========= Scheduler Communication Protocol =========

int core_client_request_job(t_core_client *client, int *jid_out, t_valores_reg *ctx_out) {
    if (!client || !jid_out || !ctx_out) return -1;

    uint32_t jid;
    if (!lc_job(connection_fd(client->conn_sched), &jid, ctx_out->v)) return -1;
    client->current_jid = jid;
    *jid_out = (int)jid;
    return 0;
}

int core_client_notify_interrupt(
    t_core_client *client,
    int jid,
    t_motivo motivo,
    t_valores_reg ctx) {
    if (!client) return -1;
    return lc_notify(connection_fd(client->conn_sched), jid, motivo, ctx.v, client->fault_page) ? 0 : -1;
}

int core_client_request_page_frame(
    t_core_client *client,
    int jid,
    uint32_t page_number,
    t_page_result *result_out,
    uint32_t *frame_out) {
    if (!client || !result_out || !frame_out) return -1;

    int result;
    if (!lc_frame(connection_fd(client->conn_placa), jid, page_number, &result, frame_out)) return -1;
    *result_out = (t_page_result)result;
    if (result == PAGE_FAULT) client->fault_page = page_number;
    return 0;
}

int core_client_request_alloc(
    t_core_client *client,
    int jid,
    uint32_t size) {
    if (!client) return -1;
    lc_request(connection_fd(client->conn_sched), jid, 1, "", size, NULL, 0);
    return 0;
}

int core_client_wait_alloc_addr(
    t_core_client *client,
    uint32_t *addr_out) {
    if (!client || !addr_out) return -1;
    return lc_response(connection_fd(client->conn_sched), addr_out) ? 0 : -1;
}

int core_client_request_free(
    t_core_client *client,
    int jid,
    uint32_t logic_addr) {
    if (!client) return -1;
    lc_request(connection_fd(client->conn_sched), jid, 2, "", logic_addr, NULL, 0);
    return 0;
}

int core_client_wait_free_ack(
    t_core_client *client) {
    if (!client) return -1;
    uint32_t ignored;
    return lc_response(connection_fd(client->conn_sched), &ignored) ? 0 : -1;
}

int core_client_request_load_batch(
    t_core_client *client,
    char *file_name,
    uint32_t size,
    t_page_run_array *runs) {
    if (!client || !file_name) return -1;
    return shared_syscall(client, 3, file_name, size, runs);
}

int core_client_request_label(
    t_core_client *client,
    uint32_t size,
    t_page_run_array *runs) {
    if (!client) return -1;
    return shared_syscall(client, 4, "", size, runs);
}

int core_client_request_report(
    t_core_client *client,
    uint32_t size,
    t_page_run_array *runs) {
    if (!client) return -1;
    return shared_syscall(client, 5, "", size, runs);
}

int core_client_request_save_checkpoint(
    t_core_client *client,
    char *checkpoint_name,
    uint32_t size,
    t_page_run_array *runs) {
    if (!client || !checkpoint_name) return -1;
    return shared_syscall(client, 6, checkpoint_name, size, runs);
}

int core_client_request_load_checkpoint(
    t_core_client *client,
    char *checkpoint_name,
    uint32_t size,
    t_page_run_array *runs) {
    if (!client || !checkpoint_name) return -1;
    return shared_syscall(client, 7, checkpoint_name, size, runs);
}

int core_client_request_delete_checkpoint(
    t_core_client *client,
    char *checkpoint_name) {
    if (!client || !checkpoint_name) return -1;
    return shared_syscall(client, 8, checkpoint_name, 0, NULL);
}

int core_client_request_init_job(t_core_client *client, char *job_name) {
    if (!client || !job_name) return -1;
    lc_request(connection_fd(client->conn_sched), client->current_jid, 0, job_name, 0, NULL, 0);
    uint32_t ignored;
    return lc_response(connection_fd(client->conn_sched), &ignored) ? 0 : -1;
}

int core_client_check_interrupt(t_core_client *client, bool *has_interrupt) {
    if (!client || !has_interrupt) return -1;
    return lc_interrupt(connection_fd(client->conn_sched), client->current_jid, has_interrupt) ? 0 : -1;
}

// =========== Placa Communication Protocol ===========

int core_client_request_instruction(
    t_core_client *client,
    int jid,
    uint32_t pc,
    char **inst_out) {
    if (!client || !inst_out) return -1;
    return lc_fetch(connection_fd(client->conn_placa), jid, pc, inst_out) ? 0 : -1;
}

int core_client_req_unlock_pages(t_core_client *client, int jid) {
    if (!client) return -1;
    lc_unlock(connection_fd(client->conn_placa), jid);
    return 0;
}

int core_client_req_read_ui32(
    t_core_client *client,
    int jid,
    uint32_t phys_addr,
    uint32_t *value_out) {
    if (!client || !value_out) return -1;
    return lc_read(connection_fd(client->conn_placa), jid, phys_addr, 4, value_out) ? 0 : -1;
}

int core_client_req_write_ui32(
    t_core_client *client,
    int jid,
    uint32_t phys_addr,
    uint32_t value) {
    if (!client) return -1;
    return lc_write(connection_fd(client->conn_placa), jid, phys_addr, 4, &value) ? 0 : -1;
}

int core_client_transfer(t_core_client *c, int jid, uint32_t address, uint32_t size, void *data, bool writing) {
    if (!c || !data || size > 4) return -1;
    int fd = connection_fd(c->conn_placa);
    return (writing ? lc_write(fd, jid, address, size, data) : lc_read(fd, jid, address, size, data)) ? 0 : -1;
}
