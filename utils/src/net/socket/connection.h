#ifndef UTILS_CONNECTION_H
#define UTILS_CONNECTION_H

#include <net/protocol/package.h>

#include <stdbool.h>

/// @brief Wrapper for a TCP socket.
typedef struct t_connection t_connection;

// Creates a connection using the socket file descriptor.
// The connection claims ownership of the fd and closes it when necessary.
// Remember to destroy the connection with 'connection_destroy'.
t_connection *connection_create(int socket_fd);

void connection_close(t_connection *connection);
void connection_destroy(t_connection *connection);

int connection_send_all(t_connection *connection, const uint8_t *data, uint32_t size);
int connection_recv_all(t_connection *connection ,uint8_t *data, uint32_t size);

bool connection_is_closed(const t_connection *connection);
int connection_fd(const t_connection *connection);
void connection_set_shared_protocol(t_connection *connection);
bool connection_uses_shared_protocol(const t_connection *connection);

/// @brief Checks if the connection has data available for reading.
/// @param connection The connection to check.
/// @param timeout_ms The timeout in milliseconds.
/// @return true if the connection has data available for reading, false otherwise.
bool connection_has_data(const t_connection *connection, int timeout_ms);

#endif  // UTILS_CONNECTION_H
