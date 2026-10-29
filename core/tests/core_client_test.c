#include <cspecs/cspec.h>

#include <net/socket/connection.h>
#include <net/protocol/protocol.h>
#include <client/core_client.h>
#include <registros.h>
#include "mocks/sched_mock.h"

#include <sys/socket.h>
#include <pthread.h>

// =========== HELPERS =============

/// @brief Each end of the same connection.
typedef struct {
    t_connection *a;
    t_connection *b;
} conn_pair;

/// @brief Creates the two ends of a connection.
/// @return A pair of connections that represents each end.
static conn_pair make_pair(void) {
    int fds[2];
    socketpair(AF_UNIX, SOCK_STREAM, 0, fds);
    conn_pair p = { 
        .a = connection_create(fds[0]), 
        .b = connection_create(fds[1])
    };
    return p;
}

static void destroy_pair(conn_pair p) {
    connection_destroy(p.a);
    connection_destroy(p.b);
}

// ======= TEST FUNCTIONS ======

/// @brief Context of the test for operation and diagnostics.
typedef struct {
    char *error;
    int jid;
    int received_jid;
    uint32_t received_page;
    uint32_t frame;
    t_valores_reg regs;
    op_code received_req;
    uint8_t received_core_id;
} respond_ctx;

static t_package *create_dummy_pkg() {
    t_buffer *dummy_buf = buffer_create(0);
    uint8_t dummy_value = 0;
    buffer_add_ui8(dummy_buf, dummy_value);
    return package_create(OP_NONE, dummy_buf);
}

static t_package *create_assign_job_pkg(int jid, t_valores_reg regs) {
    t_buffer *buf = buffer_create(0);
    buffer_add_ui32(buf, (uint32_t)jid);
    for (int i = 0; i < CANT_REGISTROS; i++) {
        buffer_add_ui32(buf, regs.v[i]);
    }
    return package_create(OP_ASSIGN_JOB, buf);
}

static t_package *respond(t_package *req, void *vctx) {
    respond_ctx *c = vctx;

    op_code req_code = package_get_op_code(req);
    c->received_req = req_code;

    t_buffer *req_buf = package_get_buffer(req);

    if (buffer_read_ui8(req_buf, &c->received_core_id) != 0) {
        c->error = "Could not read core_id from request buffer.";
    }

    if (req_code == OP_REQ_JOB) {
        return create_assign_job_pkg(c->jid, c->regs);
    }

    return create_dummy_pkg();
}

context(core_client_tests) {
    describe("request_job") {
        it("Request job and retrieve the JID and Registers sent by the Scheduler") {
            // ------ Arrange ------
            conn_pair sched_pair = make_pair();
            conn_pair placa_pair = make_pair();
            uint8_t core_id = 3;
            t_core_client *client = core_client_create(
                core_id,
                sched_pair.a,
                placa_pair.a
            );
            should_ptr(client) not be null;
            if (!client) {
                destroy_pair(sched_pair);
                destroy_pair(placa_pair);
                return;
            }
            t_valores_reg regs_ctx = {0};
            for(int i = 0; i < CANT_REGISTROS; i++) {
                regs_ctx.v[i] = i * 2 + 1;
            }
            respond_ctx ctx = {
                .error = NULL,
                .jid = 42,
                .regs = regs_ctx,
                .received_req = OP_NONE,
                .received_core_id = 0
            };

            pthread_t tid;
            should_int(sched_mock_n_serve(sched_pair.b, respond, &ctx, 1, &tid))
                be equal to(0);
            
            // ------ Act ------
            int jid = 0;
            t_valores_reg regs = {0};
            int rc = core_client_request_job(client, &jid, &regs);

            // ----- Assert ------
            should_int(rc) be equal to(0);
            should_int(jid) be equal to(42);
            for (int i = 0; i < CANT_REGISTROS; i++) {
                should_int(regs.v[i]) be equal to(i * 2 + 1);
                if (regs.v[i] != i * 2 + 1) break;
            }

            should_ptr(ctx.error) be null;
            should_int(ctx.received_req) be equal to(OP_REQ_JOB);
            should_int(ctx.received_core_id) be equal to(core_id);

            // ----- Cleanup -----
            pthread_join(tid, NULL);
            core_client_destroy(client);
            connection_destroy(sched_pair.b);
            connection_destroy(placa_pair.b);

        } end
    } end
}
