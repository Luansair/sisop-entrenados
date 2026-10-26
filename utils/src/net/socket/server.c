#include "server.h"
#include <sys/socket.h>
#include <netdb.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

struct t_server {
    int socket_fd;
    bool is_closed;
};

t_server* server_start(const char *port) {
    if(!port) return NULL;

    t_server* server = malloc(sizeof(t_server));

    if(!server) return NULL;
    server->socket_fd = -1;
    server->is_closed = true;

    struct addrinfo hints, *server_info;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    int status = getaddrinfo(NULL, port, &hints, &server_info);

    if (status != 0) {
        free(server);
        return NULL;
    }

    int socket_fd = -1;

    for (struct addrinfo *current = server_info; current != NULL; current = current->ai_next) {
        socket_fd = socket(current->ai_family, 
                           current->ai_socktype, 
                           current->ai_protocol);
        
        if (socket_fd == -1) continue;
        
        int reuse = 1;
        if(setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) == -1) {
            close(socket_fd);
            socket_fd = -1;
            continue;
        }

        if (bind(socket_fd, current->ai_addr,current->ai_addrlen) == -1) {
            close(socket_fd);
            socket_fd = -1;
            continue;
        }

        // Everything is OK
        break;
    }
    freeaddrinfo(server_info);

    if (socket_fd == -1) {
        free(server);
        return NULL;
    }

    if (listen(socket_fd, SOMAXCONN) == -1) {
        close(socket_fd);
        free(server);
        return NULL;
    }

    server->socket_fd = socket_fd;
    server->is_closed = false;

    return server;
}

t_connection* server_accept(t_server *server) {
    if (!server) return NULL;

    int connect_skt_fd = accept(server->socket_fd, NULL, NULL); // Espero... -> Algun programa que haga connect(IP, Puerto), donde esta IP y puerto es de ESTE MODULO.
    if (connect_skt_fd == -1) {
        return NULL;
    }

    t_connection* connection = connection_create(connect_skt_fd);
    if (!connection) {
        close(connect_skt_fd);
        return NULL;
    };

    return connection;
}

void server_close(t_server *server) {
    if(!server) return;
    if(server->is_closed) return;

    close(server->socket_fd);

    server->socket_fd = -1;
    server->is_closed = true;
}

void server_destroy(t_server *server) {
    if(!server) return;

    server_close(server);
    free(server);
}
