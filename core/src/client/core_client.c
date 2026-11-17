#include "core_client.h"

#include <net/protocol/protocol.h>

#include <stdlib.h>
#include <string.h>
#include <utils/core_compat.h>
struct t_core_client {
    t_connection *conn_sched;
    t_connection *conn_placa;
    uint8_t core_id;
    uint32_t current_jid;
    uint32_t fault_page;
};

// ========= Internal Helper Functions =========

static int buffer_read_values_reg(t_buffer *buffer, t_valores_reg *ctx_out) {
    if(!buffer || !ctx_out) return -1;

    for (int i = 0; i < CANT_REGISTROS; i++) {
        uint32_t value;
        if(buffer_read_ui32(buffer, &value) == -1) return -1;
        ctx_out->v[i] = value;
    }
    return 0;
}

static int buffer_add_values_reg(t_buffer *buffer, const t_valores_reg *ctx) {
    if(!buffer || !ctx) return -1;

    for (int i = 0; i < CANT_REGISTROS; i++) {
        if(buffer_add_ui32(buffer, ctx->v[i]) == -1) return -1;
    }
    return 0;
}

/// @brief Adds each run as a pair of physical addresses to a buffer.
/// @param buffer Where the physical addresses are added.
/// @param runs Where to get each pair of physical addresses to add.
/// @return 0 on success, -1 on error.
static int buffer_add_runs(t_buffer *buffer, const t_page_run_array *runs) {
    if (!buffer) return -1;
    if (!runs) return -1;
    size_t runs_n = run_array_size(runs);
    for (int i = 0; i < runs_n; i++) {
        t_page_run run;
        if (run_array_get(runs, i, &run) != 0) return -1;
        if (buffer_add_ui32(buffer, run.phys_addr) != 0) return -1;
        if (buffer_add_ui32(buffer, run.phys_addr + run.length) != 0) return -1;
    }
    return 0;
}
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
    free(pairs); return 0;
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
    if (client && connection_uses_shared_protocol(client->conn_sched)) {
        uint32_t jid;
        if (!jid_out || !ctx_out || !lc_job(connection_fd(client->conn_sched), &jid, ctx_out->v)) return -1;
        client->current_jid = jid; *jid_out = (int)jid; return 0;
    }

    if(!client || !jid_out || !ctx_out) return -1;
    if (connection_is_closed(client->conn_sched)) return -1;

    t_buffer *buffer_req = buffer_create(sizeof(client->core_id));
    if(!buffer_req) return -1;

    if (buffer_add_ui8(buffer_req, client->core_id) == -1) {
        buffer_destroy(buffer_req);
        return -1;
    }

    t_package *pkg_req = package_create(OP_REQ_JOB, buffer_req);
    if(!pkg_req) {
        buffer_destroy(buffer_req);
        return -1;
    }

    if(protocol_send_package(client->conn_sched, pkg_req) == -1) {
        package_destroy(pkg_req);
        return -1;
    }
    package_destroy(pkg_req);

    t_package *pkg_resp = NULL;
    if(protocol_recv_package(client->conn_sched, &pkg_resp) == -1) {
        return -1;
    }

    if(package_get_op_code(pkg_resp) != OP_ASSIGN_JOB) {
        package_destroy(pkg_resp);
        return -1;
    }

    t_buffer *buffer_res = package_get_buffer(pkg_resp);
    if(!buffer_res) {
        package_destroy(pkg_resp);
        return -1;
    }

    uint32_t jid_net;
    if(buffer_read_ui32(buffer_res, &jid_net) == -1) {
        package_destroy(pkg_resp);
        return -1;
    }
    *jid_out = (int)jid_net;

    // Read the context values from the buffer
    if(buffer_read_values_reg(buffer_res, ctx_out) == -1) {
        package_destroy(pkg_resp);
        return -1;
    }

    package_destroy(pkg_resp);
    return 0;
}

int core_client_notify_interrupt(
    t_core_client *client,
    int jid,
    t_motivo motivo,
    t_valores_reg ctx) {
    if (client && connection_uses_shared_protocol(client->conn_sched))
        return lc_notify(connection_fd(client->conn_sched), jid, motivo, ctx.v, client->fault_page) ? 0 : -1;

    if (!client) return -1;
    if (connection_is_closed(client->conn_sched)) return -1;

    if (jid < 0) return -1;
    if (motivo >= reason_count) return -1;

    t_buffer *buffer = buffer_create(sizeof(jid) + sizeof(ctx) + sizeof(motivo));
    if (!buffer) return -1;

    if (buffer_add_ui32(buffer, (uint32_t)jid) == -1) {
        buffer_destroy(buffer);
        return -1;
    }

    if (buffer_add_ui8(buffer, (uint8_t)motivo) == -1) {
        buffer_destroy(buffer);
        return -1;
    }

    if (buffer_add_values_reg(buffer, &ctx) == -1) {
        buffer_destroy(buffer);
        return -1;
    }

    t_package *pkg = package_create(OP_NOTIFY_INTERRUPT, buffer);
    if (!pkg) {
        buffer_destroy(buffer);
        return -1;
    }

    if (protocol_send_package(client->conn_sched, pkg) == -1) {
        package_destroy(pkg);
        return -1;
    }
    
    package_destroy(pkg);

    return 0;
}

int core_client_request_page_frame(
    t_core_client *client,
    int jid,
    uint32_t page_number,
    t_page_result *result_out,
    uint32_t *frame_out) {
    if (client && connection_uses_shared_protocol(client->conn_placa)) {
        int result;
        if (!result_out || !frame_out || !lc_frame(connection_fd(client->conn_placa), jid, page_number, &result, frame_out)) return -1;
        *result_out = (t_page_result)result;
        if (result == PAGE_FAULT) client->fault_page = page_number;
        return 0;
    }

    if (!client || !frame_out || !result_out) return -1;
    if (connection_is_closed(client->conn_placa)) return -1;

    // Prepare the request package to send to the Placa (memory) module.
    t_buffer *buffer_req = buffer_create(sizeof(jid) + sizeof(page_number));
    if (!buffer_req) return -1;

    if (buffer_add_ui32(buffer_req, (uint32_t)jid) == -1) {
        buffer_destroy(buffer_req);
        return -1;
    }

    if (buffer_add_ui32(buffer_req, page_number) == -1) {
        buffer_destroy(buffer_req);
        return -1;
    }

    t_package *pkg_req = package_create(OP_REQ_FRAME, buffer_req);
    if (!pkg_req) {
        buffer_destroy(buffer_req);
        return -1;
    }

    if (protocol_send_package(client->conn_placa, pkg_req) == -1) {
        package_destroy(pkg_req);
        return -1;
    }
    
    package_destroy(pkg_req);

    // Wait for the response package from the Placa (memory) module.
    t_package *pkg_resp = NULL;
    if (protocol_recv_package(client->conn_placa, &pkg_resp) == -1) {
        return -1;
    }

    if(package_get_op_code(pkg_resp) != OP_RES_FRAME) {
        package_destroy(pkg_resp);
        return -1;
    }

    t_buffer *buffer_res = package_get_buffer(pkg_resp);
    if(!buffer_res) {
        package_destroy(pkg_resp);
        return -1;
    }

    uint8_t result_code;
    if(buffer_read_ui8(buffer_res, &result_code) == -1) {
        package_destroy(pkg_resp);
        return -1;
    }
    t_page_result result = (t_page_result)result_code;
    uint32_t frame = 0; // Initialize frame to zero

    if (result == PAGE_OK) {
        if(buffer_read_ui32(buffer_res, &frame) == -1) {
            package_destroy(pkg_resp);
            return -1;
        }
    }
    
    *result_out = result;
    *frame_out = frame;

    package_destroy(pkg_resp);
    return 0;
}

int core_client_request_alloc( 
    t_core_client *client, 
    int jid, 
    uint32_t size) {
    if (client && connection_uses_shared_protocol(client->conn_sched)) {
        lc_request(connection_fd(client->conn_sched), jid, 1, "", size, NULL, 0); return 0;
    }

    if (!client) return -1;
    if (connection_is_closed(client->conn_sched)) return -1;

    t_buffer *buffer = buffer_create(sizeof(jid) + sizeof(size));
    if (!buffer) return -1;

    if (buffer_add_ui32(buffer, (uint32_t)jid) == -1) {
        buffer_destroy(buffer);
        return -1;
    }

    if (buffer_add_ui32(buffer, size) == -1) {
        buffer_destroy(buffer);
        return -1;
    }

    t_package *pkg = package_create(OP_REQ_ALLOC, buffer);
    if (!pkg) {
        buffer_destroy(buffer);
        return -1;
    }

    if (protocol_send_package(client->conn_sched, pkg) == -1) {
        package_destroy(pkg);
        return -1;
    }
    
    package_destroy(pkg);

    return 0;
}

int core_client_wait_alloc_addr(
    t_core_client *client, 
    uint32_t *addr_out) {
    if (client && connection_uses_shared_protocol(client->conn_sched))
        return addr_out && lc_response(connection_fd(client->conn_sched), addr_out) ? 0 : -1;

    if (!client || !addr_out) return -1;
    if (connection_is_closed(client->conn_sched)) return -1;

    t_package *pkg_resp = NULL;
    if (protocol_recv_package(client->conn_sched, &pkg_resp) == -1) {
        return -1;
    }

    if(package_get_op_code(pkg_resp) != OP_RES_ALLOC) {
        package_destroy(pkg_resp);
        return -1;
    }

    t_buffer *buffer = package_get_buffer(pkg_resp);
    if(!buffer) {
        package_destroy(pkg_resp);
        return -1;
    }

    uint32_t logic_addr;
    if(buffer_read_ui32(buffer, &logic_addr) == -1) {
        package_destroy(pkg_resp);
        return -1;
    }

    *addr_out = logic_addr;

    package_destroy(pkg_resp);
    return 0;
}

int core_client_request_free(
    t_core_client *client,
    int jid,
    uint32_t logic_addr) {
    if (client && connection_uses_shared_protocol(client->conn_sched)) {
        lc_request(connection_fd(client->conn_sched), jid, 2, "", logic_addr, NULL, 0); return 0;
    }

    if (!client) return -1;
    if (connection_is_closed(client->conn_sched)) return -1;

    t_buffer *buffer = buffer_create(0);
    if (!buffer) return -1;

    if (buffer_add_ui32(buffer, (uint32_t)jid) != 0) {
        buffer_destroy(buffer);
        return -1;
    }

    if (buffer_add_ui32(buffer, logic_addr) != 0) {
        buffer_destroy(buffer);
        return -1;
    }

    t_package *package = package_create(OP_REQ_FREE, buffer);
    if (!package) {
        buffer_destroy(buffer);
        return -1;
    }

    if (protocol_send_package(client->conn_sched, package) != 0) {
        package_destroy(package);
        return -1;
    }

    package_destroy(package);
    return 0;

}

int core_client_wait_free_ack(
    t_core_client *client) {
    if (client && connection_uses_shared_protocol(client->conn_sched)) {
        uint32_t ignored; return lc_response(connection_fd(client->conn_sched), &ignored) ? 0 : -1;
    }

    if (!client) return -1;
    if (connection_is_closed(client->conn_sched)) return -1;

    t_package *pkg = NULL;
    if (protocol_recv_package(client->conn_sched, &pkg) != 0) return -1;

    if (package_get_op_code(pkg) != OP_FREE_ACK) {
        package_destroy(pkg);
        return -1;
    }

    package_destroy(pkg);
    return 0;
}

int core_client_request_load_batch(
    t_core_client *client,
    char *file_name,
    uint32_t size,
    t_page_run_array *runs) {
    if (client && connection_uses_shared_protocol(client->conn_sched)) return shared_syscall(client, 3, file_name, size, runs);

    if (!client) return -1;
    if (!file_name) return -1;
    if (connection_is_closed(client->conn_sched)) return -1;
    
    t_buffer *buffer = buffer_create(0);
    if (!buffer) return -1;

    if (buffer_add_string(buffer, file_name) != 0) {
        buffer_destroy(buffer);
        return -1;
    }

    if (buffer_add_ui32(buffer, size) != 0) {
        buffer_destroy(buffer);
        return -1;
    }

    if (buffer_add_runs(buffer, runs) != 0) {
        buffer_destroy(buffer);
        return -1;
    }

    t_package *package = package_create(OP_REQ_LOAD_BATCH, buffer);
    if (!package) {
        buffer_destroy(buffer);
        return -1;
    }

    if (protocol_send_package(client->conn_sched, package) != 0) {
        package_destroy(package);
        return -1;
    }

    package_destroy(package);
    return 0;
}

int core_client_request_label(
    t_core_client *client,
    uint32_t size,
    t_page_run_array *runs) {
    if (client && connection_uses_shared_protocol(client->conn_sched)) return shared_syscall(client, 4, "", size, runs);

    if (!client) return -1;

    t_buffer *buffer = buffer_create(0);
    if (!buffer) return -1;

    if (buffer_add_ui32(buffer, size) != 0) { buffer_destroy(buffer); return -1; }
    if (buffer_add_runs(buffer, runs) != 0) { buffer_destroy(buffer); return -1; }

    t_package *pkg = package_create(OP_REQ_LABEL, buffer);
    if (!pkg) { buffer_destroy(buffer); return -1; }

    if (protocol_send_package(client->conn_sched, pkg) != 0) { package_destroy(pkg); return -1; }
    package_destroy(pkg);
    return 0;
}

int core_client_request_report(
    t_core_client *client,
    uint32_t size,
    t_page_run_array *runs) {
    if (client && connection_uses_shared_protocol(client->conn_sched)) return shared_syscall(client, 5, "", size, runs);

    if (!client) return -1;

    t_buffer *buffer = buffer_create(0);
    if (!buffer) return -1;

    if (buffer_add_ui32(buffer, size) != 0) { buffer_destroy(buffer); return -1; }
    if (buffer_add_runs(buffer, runs) != 0) { buffer_destroy(buffer); return -1; }

    t_package *pkg = package_create(OP_REQ_REPORT, buffer);
    if (!pkg) { buffer_destroy(buffer); return -1; }

    if (protocol_send_package(client->conn_sched, pkg) != 0) { package_destroy(pkg); return -1; }
    package_destroy(pkg);
    return 0;
}

int core_client_request_save_checkpoint(
    t_core_client *client,
    char *checkpoint_name,
    uint32_t size,
    t_page_run_array *runs) {
    if (client && connection_uses_shared_protocol(client->conn_sched)) return shared_syscall(client, 6, checkpoint_name, size, runs);

    if (!client) return -1;
    if (!checkpoint_name) return -1;

    t_buffer *buffer = buffer_create(0);
    if (!buffer) return -1;

    if (buffer_add_string(buffer, checkpoint_name) != 0) { buffer_destroy(buffer); return -1; }
    if (buffer_add_ui32(buffer, size) != 0) { buffer_destroy(buffer); return -1; }
    if (buffer_add_runs(buffer, runs) != 0) { buffer_destroy(buffer); return -1; }

    t_package *pkg = package_create(OP_REQ_SAVE_CHECKPOINT, buffer);
    if (!pkg) { buffer_destroy(buffer); return -1; }

    if (protocol_send_package(client->conn_sched, pkg) != 0) { package_destroy(pkg); return -1; }
    package_destroy(pkg);
    return 0;
}

int core_client_request_load_checkpoint(
    t_core_client *client,
    char *checkpoint_name,
    uint32_t size,
    t_page_run_array *runs) {
    if (client && connection_uses_shared_protocol(client->conn_sched)) return shared_syscall(client, 7, checkpoint_name, size, runs);

    if (!client) return -1;
    if (!checkpoint_name) return -1;

    t_buffer *buffer = buffer_create(0);
    if (!buffer) return -1;

    if (buffer_add_string(buffer, checkpoint_name) != 0) { buffer_destroy(buffer); return -1; }
    if (buffer_add_ui32(buffer, size) != 0) { buffer_destroy(buffer); return -1; }
    if (buffer_add_runs(buffer, runs) != 0) { buffer_destroy(buffer); return -1; }

    t_package *pkg = package_create(OP_REQ_LOAD_CHECKPOINT, buffer);
    if (!pkg) { buffer_destroy(buffer); return -1; }

    if (protocol_send_package(client->conn_sched, pkg) != 0) { package_destroy(pkg); return -1; }
    package_destroy(pkg);
    return 0;
}

int core_client_request_delete_checkpoint(
    t_core_client *client,
    char *checkpoint_name) {
    if (client && connection_uses_shared_protocol(client->conn_sched)) return shared_syscall(client, 8, checkpoint_name, 0, NULL);

    if (!client) return -1;
    if (!checkpoint_name) return -1;

    t_buffer *buffer = buffer_create(0);
    if (!buffer) return -1;

    if (buffer_add_string(buffer, checkpoint_name) != 0) { buffer_destroy(buffer); return -1; }

    t_package *pkg = package_create(OP_REQ_DELETE_CHECKPOINT, buffer);
    if (!pkg) { buffer_destroy(buffer); return -1; }

    if (protocol_send_package(client->conn_sched, pkg) != 0) { package_destroy(pkg); return -1; }
    package_destroy(pkg);
    return 0;
}

int core_client_request_init_job(t_core_client *client, char *job_name) {
    if (client && connection_uses_shared_protocol(client->conn_sched)) {
        uint32_t ignored;
        lc_request(connection_fd(client->conn_sched), client->current_jid, 0, job_name, 0, NULL, 0);
        return lc_response(connection_fd(client->conn_sched), &ignored) ? 0 : -1;
    }

    if (!client) return -1;
    if (!job_name) return -1;

    t_buffer *buffer = buffer_create(0);
    if (!buffer) return -1;

    if (buffer_add_string(buffer, job_name) != 0) { buffer_destroy(buffer); return -1; }

    t_package *pkg = package_create(OP_REQ_INIT_JOB, buffer);
    if (!pkg) { buffer_destroy(buffer); return -1; }

    if (protocol_send_package(client->conn_sched, pkg) != 0) { package_destroy(pkg); return -1; }
    package_destroy(pkg);
    return 0;
}

int core_client_check_interrupt(t_core_client *client, bool *has_interrupt) {
    if (client && connection_uses_shared_protocol(client->conn_sched))
        return has_interrupt && lc_interrupt(connection_fd(client->conn_sched), client->current_jid, has_interrupt) ? 0 : -1;

    if (!client || !has_interrupt) return -1;
    if (connection_is_closed(client->conn_sched)) return -1;

    if (!connection_has_data(client->conn_sched, 0)) {
        *has_interrupt = false;
        return 0;
    }

    t_package *pkg_resp = NULL;
    if (protocol_recv_package(client->conn_sched, &pkg_resp) == -1) {
        return -1;
    }

    if(package_get_op_code(pkg_resp) != OP_INTERRUPT) {
        package_destroy(pkg_resp);
        return -1;
    }

    t_buffer *buffer = package_get_buffer(pkg_resp);
    if(!buffer) {
        package_destroy(pkg_resp);
        return -1;
    }

    uint8_t interrupt_flag;
    if(buffer_read_ui8(buffer, &interrupt_flag) == -1) {
        package_destroy(pkg_resp);
        return -1;
    }

    *has_interrupt = (interrupt_flag != 0);

    package_destroy(pkg_resp);
    return 0;
}

// =========== Placa Communication Protocol ===========

int core_client_request_instruction(
    t_core_client *client, 
    int jid,
    uint32_t pc, 
    char **inst_out) {
    if (client && connection_uses_shared_protocol(client->conn_placa)) return lc_fetch(connection_fd(client->conn_placa), jid, pc, inst_out) ? 0 : -1;

    if (!client || !inst_out) return -1;
    if (connection_is_closed(client->conn_placa)) return -1;

    t_buffer *buffer = buffer_create(sizeof(jid) + sizeof(pc));
    if (!buffer) return -1;

    if (buffer_add_ui32(buffer, (uint32_t)jid) == -1) {
        buffer_destroy(buffer);
        return -1;
    }

    if (buffer_add_ui32(buffer, pc) == -1) {
        buffer_destroy(buffer);
        return -1;
    }

    t_package *pkg_req = package_create(OP_REQ_INST, buffer);
    if (!pkg_req) {
        buffer_destroy(buffer);
        return -1;
    }

    if (protocol_send_package(client->conn_placa, pkg_req) == -1) {
        package_destroy(pkg_req);
        return -1;
    }
    
    package_destroy(pkg_req);

    t_package *pkg_resp = NULL;
    if (protocol_recv_package(client->conn_placa, &pkg_resp) == -1) {
        return -1;
    }

    if(package_get_op_code(pkg_resp) != OP_RES_INST) {
        package_destroy(pkg_resp);
        return -1;
    }

    t_buffer *buffer_resp = package_get_buffer(pkg_resp);
    if(!buffer_resp) {
        package_destroy(pkg_resp);
        return -1;
    }

    char *inst_str = buffer_read_string(buffer_resp);

    if (!inst_str) {
        package_destroy(pkg_resp);
        return -1;
    }
    
    *inst_out = inst_str;

    package_destroy(pkg_resp);
    return 0;
}

int core_client_req_unlock_pages(t_core_client *client, int jid) {
    if (client && connection_uses_shared_protocol(client->conn_placa)) {
        lc_unlock(connection_fd(client->conn_placa), jid); return 0;
    }

    if (!client) return -1;

    t_buffer *buffer = buffer_create(0);
    if (!buffer) return -1;

    if (buffer_add_ui32(buffer, (uint32_t)jid) != 0) {
        buffer_destroy(buffer); return -1;
    }
    t_package *pkg = package_create(OP_REQ_UNLOCK_PAGES, buffer);
    if (!pkg) { buffer_destroy(buffer); return -1; }

    if (protocol_send_package(client->conn_placa, pkg) != 0) {
        package_destroy(pkg); return -1;
    }
    package_destroy(pkg);
    return 0;
}

int core_client_req_read_ui32( 
    t_core_client *client,
    int jid,
    uint32_t phys_addr,
    uint32_t *value_out) {
    if (client && connection_uses_shared_protocol(client->conn_placa)) return value_out && lc_read(connection_fd(client->conn_placa), jid, phys_addr, 4, value_out) ? 0 : -1;

    if (!client) return -1;
    if (!value_out) return -1;

    t_buffer *req_buff = buffer_create(0);
    if (!req_buff) return -1;
    // The JID
    if (buffer_add_ui32(req_buff, (uint32_t)jid) != 0) {
        buffer_destroy(req_buff); return -1;
    }
    // Address to start reading the ui32 number
    if (buffer_add_ui32(req_buff, phys_addr) != 0) {
        buffer_destroy(req_buff); return -1;
    }
    // Size of bytes to read, since its one ui32 number its size is 4 bytes.
    if (buffer_add_ui32(req_buff, sizeof(uint32_t)) != 0) {
        buffer_destroy(req_buff); return -1;
    }
    t_package *req = package_create(OP_REQ_READ, req_buff);
    if (!req) { buffer_destroy(req_buff); return -1; }

    if (protocol_send_package(client->conn_placa, req) != 0) {
        package_destroy(req); return -1;
    }
    package_destroy(req);

    // Receive the value read.
    t_package *res = NULL;
    if (protocol_recv_package(client->conn_placa, &res) != 0) {
        return -1;
    }
    if (package_get_op_code(res) != OP_RES_READ) {
        package_destroy(res); return -1;
    }
    t_buffer *res_buff = package_get_buffer(res);
    if (!res_buff) { package_destroy(res); return -1; }
    
    uint32_t val_read;
    if (buffer_read_ui32(res_buff, &val_read) != 0) {
        package_destroy(res); return -1;
    }

    *value_out = val_read;
    return 0; 
}

int core_client_req_write_ui32(
    t_core_client *client,
    int jid,
    uint32_t phys_addr,
    uint32_t value) {
    if (client && connection_uses_shared_protocol(client->conn_placa)) return lc_write(connection_fd(client->conn_placa), jid, phys_addr, 4, &value) ? 0 : -1;

    if (!client) return -1;

    t_buffer *req_buff = buffer_create(0);
    if (!req_buff) return -1;
    // The JID
    if (buffer_add_ui32(req_buff, (uint32_t)jid) != 0) {
        buffer_destroy(req_buff); return -1;
    }
    // Address to start writing the ui32 number.
    if (buffer_add_ui32(req_buff, phys_addr) != 0) {
        buffer_destroy(req_buff); return -1;
    }
    // Size of bytes to write, since its one ui32 number its size is 4 bytes.
    if (buffer_add_ui32(req_buff, sizeof(uint32_t)) != 0) {
        buffer_destroy(req_buff); return -1;
    }
    // Content to write (the ui32 number itself)
    if (buffer_add_ui32(req_buff, value) != 0) {
        buffer_destroy(req_buff); return -1;
    }
    t_package *req = package_create(OP_REQ_WRITE, req_buff);
    if (!req) { buffer_destroy(req_buff); return -1; }

    if (protocol_send_package(client->conn_placa, req) != 0) {
        package_destroy(req); return -1;
    }
    package_destroy(req);
    return 0;
}

int core_client_transfer(t_core_client *c, int jid, uint32_t address, uint32_t size, void *data, bool writing) {
    if (!c || !data || size > 4) return -1;
    if (connection_uses_shared_protocol(c->conn_placa)) {
        int fd = connection_fd(c->conn_placa);
        return (writing ? lc_write(fd, jid, address, size, data) : lc_read(fd, jid, address, size, data)) ? 0 : -1;
    }
    if (size != 4) return -1;
    uint32_t value;
    if (writing) { memcpy(&value, data, 4); return core_client_req_write_ui32(c, jid, address, value); }
    int result = core_client_req_read_ui32(c, jid, address, &value);
    if (!result) memcpy(data, &value, 4);
    return result;
}