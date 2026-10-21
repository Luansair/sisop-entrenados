#ifndef UTILS_PROTOCOL_H
#define UTILS_PROTOCOL_H

#include <utils/connection.h>
#include <utils/package.h>

int protocol_send_package(t_connection *connection, t_package *package);
int protocol_recv_package(t_connection *connection, t_package **package);

#endif  // UTILS_PROTOCOL_H