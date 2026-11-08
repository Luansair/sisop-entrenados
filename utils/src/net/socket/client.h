#include <net/socket/connection.h>

/// Given the IP and PORT of the Server creates a TCP connection to it and returns it.
t_connection *client_connect(const char *ip, const char *port);