#include "protocol.h"
#include <stdlib.h>
#include <netdb.h>

int protocol_send_package(t_connection *connection, t_package *package) {
    if(!connection || !package) return -1;
    if(connection_is_closed(connection)) return -1;
    
    uint8_t *data;
    uint32_t data_size;

    if(package_serialize(package, &data, &data_size) == -1) return -1;

    uint32_t data_size_net = htonl(data_size);

    if(connection_send_all(connection, (uint8_t*)&data_size_net, sizeof(data_size_net)) == -1) {
        free(data);
        return -1;
    }

    if(connection_send_all(connection, data, data_size) == -1) {
        free(data);
        return -1;
    }
    free(data);
    return 0;
}

int protocol_recv_package(t_connection *connection, t_package **package) {
    if(!connection) return -1;
    if(connection_is_closed(connection)) return -1;

    uint32_t data_size_net;
    if(connection_recv_all(connection, (uint8_t*)&data_size_net, sizeof(data_size_net)) == -1) {
        return -1;
    }

    uint32_t data_size = ntohl(data_size_net);
    if (data_size == 0) return -1;

    uint8_t * data = malloc(data_size);
    if(!data) return -1;

    if (connection_recv_all(connection, data, data_size) == -1) {
        free(data);
        return -1;
    }

    t_package *pkg_recv = package_deserialize(data, data_size);

    if(!pkg_recv) {
        free(data);
        return -1;
    }

    *package = pkg_recv;
    free(data);
    return 0;
}
