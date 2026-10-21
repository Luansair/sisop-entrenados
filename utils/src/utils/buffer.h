#ifndef UTILS_BUFFER_H_
#define UTILS_BUFFER_H_

#include <stdint.h>

// Stores bytes and allows writing/reading them secuencially
typedef struct t_buffer t_buffer;

typedef enum {
    BUFFER_OK = 0,
    BUFFER_ERROR = -1
} buffer_status;

/**  
 * Creates a buffer with the requested initial capacity.
 * The caller owns the returned buffer and must destroy it with buffer_destroy()
 * @param capacity Initial capacity in bytes. Can be Zero.
 * @return A new buffer, or NULL on failure
**/
t_buffer *buffer_create(uint32_t capacity);

// Free the resources associated with the buffer
void buffer_destroy(t_buffer *buffer);

// Complete reset of the buffer.
void buffer_clean(t_buffer *buffer);

/**
* @brief Add size bytes from data to the buffer.
* This function copies 'size' bytes from 'data' into the buffer,
* starting at the current write position. If the buffer size
* is not enough, it resizes it.
* @param buffer Destination buffer to add the data to.
* @param data Source of data to add to the buffer.
* @param size Bytes to add from data to buffer.
* @return 0 on success or -1 on error (due NULL pointers).
*/
int buffer_add(t_buffer *buffer, const uint8_t *data, uint32_t size);

// Guarda size bytes del principio del buffer en la dirección data y avanza el offset
int buffer_read(t_buffer *buffer, uint8_t *data, uint32_t size);

int buffer_add_string(t_buffer *buffer, const char *string);
/**
* @brief Reads a null-terminated string from the buffer.
* @param buffer Source buffer to read the data from.
* @return The string read which is dinamically allocated or NULL.
* @note The caller of this function has to free the string. String max size is 1024 bytes.
*/
char* buffer_read_string(t_buffer *buffer);

int buffer_add_ui8(t_buffer *buffer, uint8_t value);
int buffer_read_ui8(t_buffer *buffer, uint8_t *value_out);

// Adds a 32-bit (4bytes) unsigned integer to the buffer in network byte order (big-endian).
int buffer_add_ui32(t_buffer *buffer, uint32_t value);
// Reads a 32-bit (4bytes) unsigned integer from the buffer in host byte order (little-endian or big-endian depending on the architecture).
int buffer_read_ui32(t_buffer *buffer, uint32_t *value_out);

// Change the read offset or cursor. Has to be between valid bytes.
int buffer_seek_read(t_buffer *buffer, uint32_t offset);
// Change the write offset or cursor. Has to be between valid bytes
int buffer_seek_write(t_buffer *buffer, uint32_t offset);

// Not implemented. Read and write at a position without changing buffer's offset.
// int buffer_read_at(const t_buffer *buffer, uint32_t offset, uint8_t *dest, uint32_t size);
// int buffer_write_at(t_buffer *buffer, uint32_t offset, uint8_t *source, uint32_t size);

// Resizes the buffer to the new capacity. 
int buffer_resize(t_buffer *buffer, uint32_t new_capacity);

uint8_t* buffer_get_stream(t_buffer *buffer);
uint32_t buffer_get_size(t_buffer *buffer);

#endif  // UTILS_BUFFER_H
