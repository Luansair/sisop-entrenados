#include "client.h"
#include <sys/socket.h>
#include <netdb.h>
#include <string.h>
#include <unistd.h>


t_connection *client_connect(const char *ip, const char *port) {
    if (!ip || !port) return NULL;

    struct addrinfo hints, *server_info;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    int status = getaddrinfo(ip, port, &hints, &server_info);
    if (status != 0) return NULL;

    int socket_fd = -1;

    for (struct addrinfo *current = server_info; current != NULL; current = current->ai_next) {
        socket_fd = socket(current->ai_family, 
                           current->ai_socktype, 
                           current->ai_protocol);
        
        if (socket_fd == -1) continue;
        if (connect(socket_fd, current->ai_addr, current->ai_addrlen) == 0) break;

        close(socket_fd);
        socket_fd = -1;
    }
    freeaddrinfo(server_info);

    if (socket_fd == -1) return NULL;

    t_connection *connection = connection_create(socket_fd);
    if (!connection) {
        close(socket_fd);
        return NULL;
    };

    return connection;
}