#ifndef UTILS_PACKAGE_H
#define UTILS_PACKAGE_H

#include <net/protocol/op_code.h>
#include <serialization/buffer.h>

#include <stdint.h>

static const uint8_t PACKAGE_HEADER_SIZE = 5;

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

/// @brief Serializes a package into a byte array in network byte order. It stores the operation code, the size of the payload, and the payload itself.
/// @param package The package to serialize.
/// @param out_data The serialized data. Must be freed by the caller.
/// @param out_size The size of the serialized data.
/// @return 0 on success, -1 on failure.
int package_serialize(t_package *package, uint8_t **out_data, uint32_t *out_size);

/// @brief Deserializes a byte array in network byte order into a package.
/// @param data The byte array in network byte order to deserialize.
/// @param size The size of the byte array.
/// @return A new package or NULL on failure.
t_package* package_deserialize(const uint8_t *data, uint32_t size);
#endif  // UTILS_PACKAGE_H
