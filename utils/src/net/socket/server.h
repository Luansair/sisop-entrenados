#include <net/socket/connection.h>

/// @brief TCP Server that can accept clients and creates connections with them
typedef struct t_server t_server;

/// @brief Creates a TCP Server with the given PORT ready to accept Clients.
/// @param port The port of the server
/// @return The server or NULL on error.
t_server* server_start(const char *port);

/// @brief Waits for a Client that wishes to connect to the Server.
/// @param server The TCP Server that will wait for any connection to it.
/// @return The TCP connection with the accepted Client or NULL on error.
t_connection* server_accept(t_server *server);

/// @brief Closes the Server making it impossible to accept new Clients.
/// @param server The TCP Server to close.
void server_close(t_server *server);

/// @brief Closes and destroys the Server, releasing its resources.
/// @param server The TCP Server to destroy.
void server_destroy(t_server *server);
