#ifndef PHYS_MEM_FRAME_H
#define PHYS_MEM_FRAME_H

#include <stdint.h>

/**
 * Represents a physical memory frame. 
 * It has the base physical address of the frame.
 */
typedef struct t_phys_mem_frame {
    uint32_t base_addr; ///< Base physical address of the frame
} t_phys_mem_frame;

#endif  // PHYS_MEM_FRAME_H
