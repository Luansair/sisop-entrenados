#include <cspecs/cspec.h>

#include "mocks/placa_mock.h"

#include <net/socket/connection.h>
#include <net/protocol/protocol.h>
#include <client/core_client.h>
#include <registros.h>
#include <memory/mmu.h>
#include <commons/log.h>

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

/// @brief Context of the test for operation and diagnostics.
typedef struct {
    int jid;         // Job id sent by the MMU and received by the Placa.
    uint32_t page;   // Page number calculated by the MMU and received by the Placa.
    uint32_t frame;  // Frame that the Placa has to give.
} respond_ctx;

static t_package *create_frame_pkg(uint32_t frame) {
    t_buffer *buf = buffer_create(0);
    buffer_add_ui8(buf, (uint8_t)PAGE_OK);
    buffer_add_ui32(buf, frame);
    t_package *pkg = package_create(OP_RES_FRAME, buf);
    return pkg;
}

static t_package *respond(t_package *req, void *vctx) {
    respond_ctx *c = vctx;

    t_buffer *buf = package_get_buffer(req);
    uint32_t jid = 0;
    uint32_t page = 0;

    buffer_read_ui32(buf, &jid);
    buffer_read_ui32(buf, &page);

    c->jid = (int)jid;
    c->page = page;

    return create_frame_pkg(c->frame);
}

context(mmu_test) {
    describe("translate") {
        it("Translate a logical address to a physical one") {
            // ------ Arrange ------
            conn_pair sched_pair = make_pair();
            conn_pair placa_pair = make_pair();
            uint8_t core_id = 4;
            int jid = 18;
            uint32_t page_size = 2048;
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

            // t_log *logger = log_create("mmu_test.log", "MMU_Test", true, LOG_LEVEL_DEBUG);
            t_mmu *mmu = mmu_create(client, page_size, NULL);

            respond_ctx ctx = { 
                .jid = 0,
                .page = 0,
                .frame = 15 
            };

            pthread_t tid;
            should_int(placa_mock_n_serve(placa_pair.b, respond, &ctx, 1, &tid))
                be equal to(0);
            
            // ------ Act ------
            uint32_t phys_addr = 0;
            t_page_result pr = mmu_translate(mmu, jid, 15038, &phys_addr);

            // ------ Assert -----
            should_int(ctx.jid) be equal to(jid);
            should_int(ctx.page) be equal to(7);
            should_int(pr) be equal to(PAGE_OK);
            should_int(phys_addr) be equal to(31422);

            // ----- Cleanup -----
            pthread_join(tid, NULL);
            mmu_destroy(mmu);
            core_client_destroy(client);
            connection_destroy(sched_pair.b);
            connection_destroy(placa_pair.b);
            //log_destroy(logger);
        } end
    } end
}
