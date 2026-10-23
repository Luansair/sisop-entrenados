#ifndef CORE_SYSCALL_EXECUTOR_H
#define CORE_SYSCALL_EXECUTOR_H

#include "../instruction/instruccion.h"
#include "execution_context.h"
#include "execution_result.h"

typedef t_exec_result (*t_syscall_handler)(const t_instruccion *inst, t_exec_ctx *ctx);

t_exec_result execute_syscall(const t_instruccion *inst, t_exec_ctx *ctx);

#endif  // CORE_SYSCALL_EXECUTOR_H