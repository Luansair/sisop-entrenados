#pragma once

#include <net/socket/connection.h>
#include <net/protocol/op_code.h>

#include <stdint.h>

/// Establishes a connection to the Placa module and retrieves the page size.
/// @param placa_ip The IP address of the Placa module.
/// @param placa_port The port of the Placa module.
/// @param page_size_out A pointer to store the retrieved page size.
/// @return A pointer to the established connection, or NULL on failure.
t_connection *core_connect_to_placa(
    char *placa_ip, 
    char *placa_port, 
    uint32_t *page_size_out);

/// Establishes a connection to the Scheduler module.
/// @param scheduler_ip The IP address of the Scheduler module.
/// @param scheduler_port The port of the Scheduler module.
/// @return A pointer to the established connection, or NULL on failure.
t_connection *core_connect_to_scheduler(
    char *scheduler_ip, 
    char *scheduler_port);