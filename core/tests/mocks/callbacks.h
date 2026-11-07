#include <net/protocol/package.h>

/// @brief Callback function that creates a response package given a
/// request and a context. Useful to simulate a syncronous conversation between
/// the Scheduler and its Client. Should be implemented in the test.
typedef t_package *(*t_res_fn)(t_package *req, void *ctx);

/// @brief Callback function that creates a package to send given a context.
/// Useful, for example, to simulate an asyncronous interruption from the Scheduler.
/// Should be implemented in the test.
typedef t_package *(*t_send_fn)(void *ctx);