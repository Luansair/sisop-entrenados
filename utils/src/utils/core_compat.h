#ifndef CORE_COMPAT_H
#define CORE_COMPAT_H
#include <stdint.h>
#include <stdbool.h>
/* Primitive-only interface: keeps the two historical buffer types separate. */
bool lc_handshake(int fd);
bool lc_job(int fd, uint32_t *jid, uint32_t regs[14]);
bool lc_notify(int fd, uint32_t jid, int reason, const uint32_t regs[14], uint32_t page);
bool lc_frame(int fd, uint32_t jid, uint32_t page, int *result, uint32_t *frame);
void lc_request(int fd, uint32_t jid, int type, const char *name, uint32_t arg,
                const uint32_t *pairs, int count);
bool lc_response(int fd, uint32_t *value);
bool lc_interrupt(int fd, uint32_t current_jid, bool *pending);
bool lc_fetch(int fd, uint32_t jid, uint32_t pc, char **text);
bool lc_read(int fd, uint32_t jid, uint32_t address, uint32_t size, void *data);
bool lc_write(int fd, uint32_t jid, uint32_t address, uint32_t size, const void *data);
void lc_unlock(int fd, uint32_t jid);
bool lc_page_size(int fd, uint32_t *size);
#endif
