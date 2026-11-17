#include <cspecs/cspec.h>

#include <net/socket/connection.h>
#include <utils/shared.h>
#include <client/core_client.h>
#include <registros.h>
#include "mocks/sched_mock.h"

#include <sys/socket.h>
#include <pthread.h>
#include <string.h>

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
    int jid;
    t_valores_reg regs;
    op_code received_req;
} respond_ctx;

/// @brief Plays the Planificador's side of SOLICITUD_JOB/ENVIAR_JOB, using
/// the real wire function (enviar_job) so the test exercises the actual
/// shared protocol, not a reimplementation of it.
static void respond(t_mock_request *req, int fd, void *vctx) {
    respond_ctx *c = vctx;
    c->received_req = req->codigo;

    if (req->codigo != SOLICITUD_JOB) return;

    t_contexto_ejecucion ctx;
    memcpy(ctx.registros, c->regs.v, sizeof(ctx.registros));
    enviar_job(fd, (uint32_t)c->jid, &ctx, "dummy.pseudo");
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
                .jid = 42,
                .regs = regs_ctx,
                .received_req = OK,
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

            should_int(ctx.received_req) be equal to(SOLICITUD_JOB);

            // ----- Cleanup -----
            pthread_join(tid, NULL);
            core_client_destroy(client);
            connection_destroy(sched_pair.b);
            connection_destroy(placa_pair.b);

        } end
    } end
}
