#include "core_client.h"

#include <net/protocol/protocol.h>

#include <stdlib.h>
struct t_core_client {
    t_connection *conn_sched;
    t_connection *conn_placa;
    uint8_t core_id;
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
// ========= Public API =========

t_core_client *core_client_create(uint8_t core_id ,t_connection *conn_sched, t_connection *conn_placa) {
    if(!conn_sched || !conn_placa) return NULL;

    t_core_client *client = malloc(sizeof(t_core_client));
    if(!client) return NULL;

    client->conn_sched = conn_sched;
    client->conn_placa = conn_placa;
    client->core_id = core_id;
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
