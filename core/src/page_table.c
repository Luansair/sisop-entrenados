#include "page_table.h"

t_page_result page_table_lookup(t_core_client *c, int jid, uint32_t page_number, uint32_t *frame_out) {
    if (c == NULL || frame_out == NULL) {
        return PAGE_ERROR;
    }
    t_page_result result;
    if (core_client_request_page_frame(c, jid, page_number, &result, frame_out) == -1) {
        return PAGE_ERROR;
    }
    return result;
}
