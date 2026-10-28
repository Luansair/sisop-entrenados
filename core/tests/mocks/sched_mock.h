#include <net/socket/connection.h>
#include <pthread.h>

/// @brief Callback function that creates a response package given a
/// request and a context. Useful to simulate a syncronous conversation between
/// the Scheduler and its Client. Should be implemented in the test.
typedef t_package *(*t_res_fn)(t_package *req, void *ctx);

/// @brief Callback function that creates a package to send given a context.
/// Useful, for example, to simulate an asyncronous interruption from the Scheduler.
/// Should be implemented in the test.
typedef t_package *(*t_send_fn)(void *ctx);

/** 
 * @brief Launchs a thread that simulates 'n' serves (request and response cycle) as the Scheduler.
 * If the test expect a response make sure the function 'respond' always returns something not NULL.
 * @param conn The connection which the Scheduler Mock will use
 * @param respond The function which the Scheduler Mock will use to generate the response.
 * @param ctx Parameters needed for the 'respond' function.
 * @param n Amount of serves the sched mock will do.
 * @param tid_out The ID of the thread if needed. If NULL the thread will be detached.
 * @return 0 on success, -1 on errors (invalid args, phtread failure) 
*/  
int sched_mock_n_serve(
    t_connection *conn, 
    t_res_fn respond, 
    void *ctx,
    int n,
    pthread_t *tid_out);

/**
 * @brief Launchs a thread that simulates a Scheduler sending something right away.
 * @param conn The connection which the Scheduler Mock will use
 * @param send The function which the Scheduler Mock will use to generate the message to send.
 * @param ctx The parameters needed for the 'send' function.
 * @return 0 on success, -1 on errors (invalid args, phtread failure) 
*/
// void sched_mock_single_send(t_connection *conn, t_send_fn send, void *ctx);
