#include "sched_mock.h"

#include <utils/shared.h>
#include <stdlib.h>

/// @brief Represents the arguments needed by the Scheduler
/// doing a serve.
typedef struct {
    t_connection *conn; ///< The connection which the Scheduler Mock will use
    t_res_fn respond;   ///< The function which the Scheduler Mock will use to generate the response.
    void *ctx;          ///< Parameters needed for the 'respond' function.
    int n;              ///< Amount of serves the sched mock will do.
} sched_mock_serve_args;

/// @brief Function that runs on a thread and do n serves with the given arguments.
/// @param args Arguments for doing a serve, including 'n' amount of serves.
/// @note Takes ownership of arg and release it at the end.
void *sched_n_serve_thread(void *args) {
    if (!args) return NULL;
    sched_mock_serve_args *a = args;
    int fd = connection_fd(a->conn);

    for (int i = 0; i < a->n; i++) {
        int op = recibir_operacion(fd);
        if (op == -1) { free(args); return NULL; }

        // SOLICITUD_JOB es el único request de este protocolo sin payload
        // (ver enviar_solicitud_job en utils/conexiones.c).
        t_mock_request req = {
            .codigo = (op_code)op,
            .buffer = (op == SOLICITUD_JOB) ? NULL : recibir_paquete(fd)
        };

        a->respond(&req, fd, a->ctx);

        if (req.buffer) limpiar_buffer(req.buffer);
    }
    free(args);
    return NULL;
}

int sched_mock_n_serve(
    t_connection *conn,
    t_res_fn respond,
    void *ctx,
    int n,
    pthread_t *tid_out) {
    if (!conn) return -1;
    if (!respond) return -1;

    sched_mock_serve_args *args = malloc(sizeof(sched_mock_serve_args));
    if (!args) return -1;
    *args = (sched_mock_serve_args) {
        .conn = conn,
        .respond = respond,
        .ctx = ctx,
        .n = n
    };

    pthread_t tid;
    if (pthread_create(&tid, NULL, sched_n_serve_thread, args) != 0) {
        free(args);
        return -1;
    }

    if (!tid_out) {
        pthread_detach(tid);
    } else {
        *tid_out = tid;
    }
    return 0;
}
