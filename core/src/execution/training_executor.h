
#include <registros.h>
#include <instruction/instruccion.h>
#include <execution/execution_result.h>
#include <memory/physical_addresses.h>
#include <client/core_client.h>
#include <stdint.h>


typedef t_exec_result (*t_training_handler)(const t_instruccion *inst, t_registros *registros);

t_exec_result execute_training(const t_instruccion *inst, t_registros *registros);
