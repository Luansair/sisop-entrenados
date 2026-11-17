#include <cspecs/cspec.h>

#include <net/protocol/protocol.h>
#include <net/protocol/message.h>

#include <sys/socket.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

context(protocol) {
    describe("protocol send/recv packages by socketpair") {
        int fds[2];
        t_connection *conn_a = NULL;
        t_connection *conn_b = NULL;
        int socketpair_result = -1;

        before {
            socketpair_result = socketpair(AF_UNIX, SOCK_STREAM, 0, fds);
            if (socketpair_result != 0) return;
            conn_a = connection_create(fds[0]);
            conn_b = connection_create(fds[1]);
        } end

        after {
            connection_destroy(conn_a);
            connection_destroy(conn_b);
        } end

        it ("OP_MESSAGE transmision roundstrip") {
            should_int(socketpair_result) be equal to(0);
            if (socketpair_result != 0) return;

            char *text = "HelLoU WorlD!¡";
            t_package *pkg = message_encode(text);

            should_int(protocol_send_package(conn_a, pkg)) be equal to(0);
            package_destroy(pkg);

            t_package *recv = NULL;
            should_int(protocol_recv_package(conn_b, &recv)) be equal to(0);
            should_int(package_get_op_code(recv)) be equal to(OP_MESSAGE);

            char *message = NULL;
            should_int(message_decode(recv, &message)) be equal to(0);
            if (message) should_string(message) be equal to(text);

            if (message) free(message);
            if (recv) package_destroy(recv);
        } end
    } end
}
