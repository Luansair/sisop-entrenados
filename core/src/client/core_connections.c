#include "core_connections.h"
#include <net/socket/client.h>
#include <utils/core_compat.h>
#include <stddef.h>

static t_connection *connect_shared(char *ip, char *port) {
    t_connection *c = client_connect(ip, port);
    if (!c) return NULL;
    if (!lc_handshake(connection_fd(c))) { connection_destroy(c); return NULL; }
    connection_set_shared_protocol(c);
    return c;
}
t_connection *core_connect_to_scheduler(char *ip, char *port) { return connect_shared(ip, port); }
t_connection *core_connect_to_placa(char *ip, char *port, uint32_t *size) {
    if (!size) return NULL;
    t_connection *c = connect_shared(ip, port);
    if (c && !lc_page_size(connection_fd(c), size)) { connection_destroy(c); return NULL; }
    return c;
}
