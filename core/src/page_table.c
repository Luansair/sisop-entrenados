#include "page_table.h"

t_page_result page_table_lookup(t_core_client *c, int jid, uint32_t page_number, t_phys_mem_frame *frame_out) {
    if (c == NULL || frame_out == NULL) {
        return PAGE_ERROR;
    }

    return core_client_request_page_frame(c, jid, page_number, frame_out);
}
