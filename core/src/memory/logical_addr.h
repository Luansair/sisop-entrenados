#ifndef CORE_LOGICAL_ADDR_H
#define CORE_LOGICAL_ADDR_H

#include <stdint.h>

/**
 * Represents a paginated logical memory address. 
 * It has the page number and the offset within the page.
 * Do not mistake this with a raw logical memory address, which is a single 32-bit value.
 */
typedef struct t_logical_addr {
    uint32_t n_page; ///< Page number
    uint32_t offset; ///< Offset within the page
} t_logical_addr;

#endif // CORE_LOGICAL_ADDR_H