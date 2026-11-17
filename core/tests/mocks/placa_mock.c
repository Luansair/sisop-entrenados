#include "placa_mock.h"

#include <utils/shared.h>
#include <stdlib.h>

/// @brief Represents the arguments needed by the Placa Mock to do a serve.
typedef struct {
    t_connection *conn; ///< The connection which the Placa Mock will use
    t_res_fn respond;   ///< The function which the Placa Mock will use to generate the response.
    void *ctx;          ///< Parameters needed for the 'respond' function.
    int n;              ///< Amount of serves the Placa mock will do.
} placa_mock_serve_args;

/// @brief Function that runs on a thread and do n serves with the given arguments.
/// @param args Arguments for doing a serve, including 'n' amount of serves.
/// @note Takes ownership of arg and release it at the end.
void *placa_n_serve_thread(void *args) {
    if (!args) return NULL;
    placa_mock_serve_args *a = args;
    int fd = connection_fd(a->conn);

    for (int i = 0; i < a->n; i++) {
        int op = recibir_operacion(fd);
        if (op == -1) { free(args); return NULL; }

        // OBTENER_TAM_PAGINA es el único request de este protocolo sin
        // payload (ver placa_obtener_tam_pagina en utils/conexiones.c).
        t_mock_request req = {
            .codigo = (op_code)op,
            .buffer = (op == OBTENER_TAM_PAGINA) ? NULL : recibir_paquete(fd)
        };

        a->respond(&req, fd, a->ctx);

        if (req.buffer) limpiar_buffer(req.buffer);
    }
    free(args);
    return NULL;
}

int placa_mock_n_serve(
    t_connection *conn,
    t_res_fn respond,
    void *ctx,
    int n,
    pthread_t *tid_out) {
    if (!conn) return -1;
    if (!respond) return -1;

    placa_mock_serve_args *args = malloc(sizeof(placa_mock_serve_args));
    if (!args) return -1;
    *args = (placa_mock_serve_args) {
        .conn = conn,
        .respond = respond,
        .ctx = ctx,
        .n = n
    };

    pthread_t tid;
    if (pthread_create(&tid, NULL, placa_n_serve_thread, args) != 0) {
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
