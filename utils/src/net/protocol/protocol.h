#ifndef UTILS_PROTOCOL_H
#define UTILS_PROTOCOL_H

#include <net/protocol/package.h>
#include <net/socket/connection.h>

int protocol_send_package(t_connection *connection, t_package *package);
int protocol_recv_package(t_connection *connection, t_package **package);

#endif  // UTILS_PROTOCOL_H