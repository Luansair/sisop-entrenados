#ifndef CORE_PAGED_ADDR_H
#define CORE_PAGED_ADDR_H

#include <stdint.h>

/**
 * Represents a paginated logical memory address. 
 * It has the page number and the offset within the page.
 */
typedef struct t_paged_addr {
    uint32_t n_page; ///< Page number
    uint32_t offset; ///< Offset within the page
} t_paged_addr;

#endif // CORE_PAGED_ADDR_H