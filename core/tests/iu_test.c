#include <cspecs/cspec.h>

#include "mocks/placa_mock.h"

#include <iu.h>
#include <registros.h>
#include <job_ctx.h>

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
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, fds) != 0) {
        return (conn_pair){.a = NULL, .b = NULL};
    }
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
    int jid;
    uint32_t *page_frame;  ///< Indicates which frame correspond to each page number (index).
    uint32_t n_pages;      ///< Indicates amount of pages
} respond_ctx;


static t_package *create_dummy_pkg() {
    t_buffer *dummy_buf = buffer_create(0);
    uint8_t dummy_value = 0;
    buffer_add_ui8(dummy_buf, dummy_value);
    return package_create(OP_NONE, dummy_buf);
}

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
    if (page >= c->n_pages) return create_dummy_pkg();

    return create_frame_pkg(c->page_frame[page]);
}

context(IU_Test) {
    describe("iu_decode") {
        t_core_client *client = NULL;
        conn_pair p_placa = {0};
        conn_pair p_sched = {0};
        t_registros *registros = NULL;

        before {
            p_placa = make_pair();
            p_sched = make_pair();
            client = core_client_create(0, p_sched.a, p_placa.a);
            registros = crear_registros();
        } end

        after {
            core_client_destroy(client);
            connection_destroy(p_sched.b);
            connection_destroy(p_placa.b);
            destruir_registros(registros);
        } end

        it ("Decode a training instruction.") {
            // cspec assertions require an active `it`, not a setup hook.
            should_ptr(client) not be null;
            should_ptr(registros) not be null;
            if (!client || !registros) return;

            char *inst_str = "FORWARD P0 P1 P2 BX";
            setear_valor_registro(registros, REG_P0, 16);
            setear_valor_registro(registros, REG_P1, 28);
            setear_valor_registro(registros, REG_P2, 4);
            t_job_ctx job = {.registros = registros, .jid = 4};

            t_mmu *mmu = mmu_create(client, 8, NULL);
            t_iu *iu = iu_create(mmu, client);

            uint32_t page_frame[7] = {4, 8, 3, 0, 15, 27, 12};
            respond_ctx ctx = {
                .jid = 0,
                .page_frame = &page_frame[0],
                .n_pages = 7,
            };
            pthread_t tid;
            placa_mock_n_serve(p_placa.b, respond, &ctx, 3, &tid);
            t_decoded decoded = {0};
            iu_decode(iu, inst_str, &job, &decoded);

            nombre_inst iname = INST_UNKNOWN;
            should_int(obt_nombre_inst(decoded.inst, &iname)) be equal to(0);
            should_int(iname) be equal to(INST_FORWARD);
            should_int(decoded.pmwl.addrs.pav[0]) be equal to(24);
            should_int(decoded.pmwl.addrs.pav[1]) be equal to(4);
            should_int(decoded.pmwl.addrs.pav[2]) be equal to(36);
            should_int(decoded.pmwl.op[0]) be equal to(MEM_OP_READ);
            should_int(decoded.pmwl.op[1]) be equal to(MEM_OP_READ);
            should_int(decoded.pmwl.op[2]) be equal to(MEM_OP_WRITE);

            pthread_join(tid, NULL);
            iu_destroy(iu);
            decoded_destroy(&decoded);
        } end
    } end
}
