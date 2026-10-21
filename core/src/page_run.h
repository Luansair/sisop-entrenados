#ifndef PAGE_RUN_H
#define PAGE_RUN_H

#include <stdint.h>

#include "phys_mem_frame.h"

/**
 * Represents a contiguous run of physical memory in a single page. 
 * It has the start physical address and the length of the run.
 */
typedef struct t_page_run {
    uint32_t phys_addr;
    uint32_t length;
} t_page_run;

#endif  // PAGE_RUN_H
