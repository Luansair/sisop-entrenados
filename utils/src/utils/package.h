#ifndef UTILS_PACKAGE_H
#define UTILS_PACKAGE_H

#include <stdint.h>
#include "buffer.h"

static const uint8_t PACKAGE_HEADER_SIZE = sizeof(uint32_t) * 2;

// Operation code
typedef enum {
    OP_NONE,      // No operation. 
    OP_HANDSHAKE_REQ,
    OP_HANDSHAKE_RES,
	OP_MESSAGE,
    OP_JOB,
    op_code_types  // Operation code limit. Always check against this.
} op_code;

// Represents an operation and its payload
typedef struct t_package t_package;

/**
 * @brief Creates a package with the given operation and buffer.
 * @param operation Operation code of the package.
 * @param buffer Contains the payload and its size.
 * @returns A new package or NULL on failure.
 * @note The package takes ownership of the buffer.
 * @note The package must be destroyed with package_destroy()
 */
t_package* package_create(op_code operation, t_buffer *buffer);

op_code package_get_op_code(const t_package *package);
t_buffer* package_get_buffer(const t_package *package);

// Destroy the package and its buffer.
void package_destroy(t_package *package);

int package_serialize(t_package *package, uint8_t **out_data, uint32_t *out_size);
t_package* package_deserialize(const uint8_t *data, uint32_t size);
#endif  // UTILS_PACKAGE_H
