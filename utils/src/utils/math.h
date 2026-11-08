#ifndef UTILS_MATH_H
#define UTILS_MATH_H

#include <stdint.h>

static inline uint32_t min_ui32(uint32_t a, uint32_t b) {
    return (a < b) ? a : b;
}

#endif // UTILS_MATH_H