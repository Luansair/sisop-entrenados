#ifndef CORE_IU
#define CORE_IU

#include <memory/mmu.h>
#include <job_ctx.h>
#include <decoded.h>

#include <commons/log.h>

typedef enum {
    DECODE_OK,
    DECODE_ERROR,
    DECODE_PAGE_FAULT
} t_decode_result;

/// @brief Instruction Unit (IU). Its responsible of fetching instructions and decoding them.
typedef struct t_iu t_iu;

t_iu *iu_create(t_mmu *mmu, t_core_client *client);

int iu_fetch(t_iu *iu,  const t_job_ctx *jctx, char **inst_str_out);

t_decode_result iu_decode(
    t_iu *iu, 
    const char *inst_str, 
    const t_job_ctx *jctx, 
    t_decoded *decoded_out
);

void iu_destroy(t_iu *iu);

#endif  // CORE_IU