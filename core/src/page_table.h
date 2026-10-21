#ifndef CORE_PAGE_TABLE_H
#define CORE_PAGE_TABLE_H

#include <stdint.h>
#include "phys_mem_frame.h"
#include "core_client.h"
#include "page_result.h"

/**
 * Looks up a page in the page table of a Placa Module.
 * @param c The core client which connects with Placa Module.
 * @param jid The job ID.
 * @param page_number The page number to look up.
 * @param frame_out The physical memory frame associated with the page, if found.
 * @return The result of the lookup operation.
 */
t_page_result page_table_lookup(t_core_client *c, int jid, uint32_t page_number, t_phys_mem_frame *frame_out);  

#endif // CORE_PAGE_TABLE_H