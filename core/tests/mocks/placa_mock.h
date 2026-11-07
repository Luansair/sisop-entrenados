#include "callbacks.h"
#include <net/socket/connection.h>
#include <pthread.h>

/**
 * @brief Launchs a thread that simulates 'n' serves from the Placa.
 * @param conn The connection used by the Placa.
 * @param respond The function used by the Placa to generate a response.
 * If the test expect a response make sure this always returns something not NULL.
 * @param ctx Arguments needed by the 'respond' function.
 * @param n Number of serves the mock will do.
 * @param tid_out ID of the thread launched or NULL. If NULL the thread will be detached.
 * @return 0 on success, -1 on error (invalid args, phtread failure).
 */
int placa_mock_n_serve(
    t_connection *conn,
    t_res_fn respond,
    void *ctx,
    int n,
    pthread_t *tid_out
);