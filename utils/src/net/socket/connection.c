#include "connection.h"
#include <sys/socket.h>
#include <netdb.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <poll.h>

struct t_connection {
    int socket_fd;
    bool is_closed;
    bool shared_protocol;
};

bool is_valid_socket_fd(int socket_fd) {
    int sock_type;
    socklen_t len = sizeof(sock_type);
    return (getsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &sock_type, &len) != -1);
}

t_connection* connection_create(int socket_fd) {
    if (!is_valid_socket_fd(socket_fd)) return NULL;
    
    t_connection *connection = malloc(sizeof(t_connection));

    if (!connection) return NULL;

    connection->socket_fd = socket_fd;
    connection->is_closed = false;
    connection->shared_protocol = false;

    return connection;
}

void connection_close(t_connection *connection) {
    if(!connection) return;
    if(connection->is_closed) return;

    close(connection->socket_fd);

    connection->socket_fd = -1;
    connection->is_closed = true;
}

void connection_destroy(t_connection* connection) {
    if (!connection) return;

    connection_close(connection);
    free(connection);
}

int connection_send_all(t_connection *connection, const uint8_t *data, uint32_t size) {
    if(!connection) return -1;
    if(connection->is_closed) return -1;
    if(!data) return -1;
    if(size == 0) return 0;

    uint32_t total_sent = 0;
    while (total_sent < size) {
        ssize_t sent = send(connection->socket_fd, data + total_sent, size - total_sent, MSG_NOSIGNAL);

        if (sent == -1) {
            if (errno == EPIPE || errno == ECONNRESET || errno == EBADF)
                connection_close(connection);

            else if (errno == EINTR) continue;

            break;
        }
        if (sent == 0) break;

        total_sent += (uint32_t)sent;
    }

    return total_sent == size ? 0 : -1;
}

int connection_recv_all(t_connection *connection, uint8_t *data, uint32_t size) {
    if(!connection) return -1;
    if(connection->is_closed) return -1;
    if(!data) return -1;
    if(size == 0) return 0;

    uint32_t total_recv = 0;
    while (total_recv < size) {
        ssize_t received = recv(connection->socket_fd, data + total_recv, size - total_recv, 0);

        if (received == -1) {
            if (errno == ECONNRESET)
                connection_close(connection);

            break;
        }
        if (received == 0) break;

        total_recv += (uint32_t)received;
    }

    return total_recv == size ? 0 : -1;
}

bool connection_is_closed(const t_connection *connection) {
    if(!connection) return true;
    return connection->is_closed;
}

int connection_fd(const t_connection *c) { return c ? c->socket_fd : -1; }
void connection_set_shared_protocol(t_connection *c) { if (c) c->shared_protocol = true; }
bool connection_uses_shared_protocol(const t_connection *c) { return c && c->shared_protocol; }

bool connection_has_data(const t_connection *connection, int timeout_ms) {
    if (!connection || connection->is_closed) return false;

    struct pollfd pfd;
    pfd.fd = connection->socket_fd;
    pfd.events = POLLIN; // Datos para leer

    int result = poll(&pfd, 1, timeout_ms);
    return (result > 0 && (pfd.revents & POLLIN));
}
