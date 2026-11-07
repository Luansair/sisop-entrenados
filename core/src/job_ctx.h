#ifndef CORE_JOB_CONTEXT
#define CORE_JOB_CONTEXT

#include <registros.h>

typedef struct t_job_ctx {
    t_registros *registros;
    int jid;
} t_job_ctx;

#endif  // CORE_JOB_CONTEXT
