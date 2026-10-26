#include "buffer.h"
#include <stdlib.h>
#include <string.h>
#include <netdb.h>

static const uint16_t MAX_STR_LEN = 4096u;
 struct t_buffer {
    uint32_t size;       
    uint32_t capacity;
    uint32_t read_offset;
    uint32_t write_offset;
    uint8_t* stream; 
};

static inline uint32_t buffer_min_u32(uint32_t a, uint32_t b) {
    return a < b ? a : b;
}

t_buffer *buffer_create(uint32_t capacity) {
    t_buffer* buffer = malloc(sizeof(t_buffer));

    if (!buffer) return NULL;

    buffer->size = 0;
    buffer->capacity = 0;
    buffer->write_offset = 0;
    buffer->read_offset = 0;
    buffer->stream = NULL;

    if (capacity > 0) {
        buffer->stream = malloc(capacity);
        buffer->capacity = capacity;
        if (!buffer->stream) {
            free(buffer);
            return NULL;
        }
    }
    return buffer;
}

void buffer_destroy(t_buffer *buffer) {
    if (buffer) {
        if (buffer->stream) { 
            free(buffer->stream);
        }
        free(buffer);
    }
}

void buffer_clean(t_buffer *buffer) {
    if(!buffer) return;

    if(buffer->stream) {
        free(buffer->stream);
    }
    buffer->stream = NULL;
    buffer->size = 0;
    buffer->capacity = 0;
    buffer->write_offset = 0;
    buffer->read_offset = 0;
}

int buffer_add(t_buffer *buffer, const uint8_t *data, uint32_t size) {
    if (!buffer)            return BUFFER_ERROR;
    if (!data)              return BUFFER_ERROR;
    if (buffer->size > buffer->capacity)        return BUFFER_ERROR;
    if (buffer->write_offset > buffer->size)    return BUFFER_ERROR;

    while (size > buffer->capacity - buffer->write_offset) {
        uint32_t new_capacity = 0;
        if (buffer->capacity > 0) {
            new_capacity = buffer->capacity * 2;
        } else {
            new_capacity = 32;
        }
        int res = buffer_resize(buffer, new_capacity);
        if (res == BUFFER_ERROR) return BUFFER_ERROR;    
    }

    if (!buffer->stream)    return BUFFER_ERROR;
    memcpy(buffer->stream + buffer->write_offset, data, size);
    buffer->write_offset += size;
    buffer->size += size;

    return BUFFER_OK;
}

int buffer_read(t_buffer *buffer, uint8_t *data, uint32_t size) {
    if (!buffer) return BUFFER_ERROR;
    if (!data) return BUFFER_ERROR;
    if (!buffer->stream) return BUFFER_ERROR;
    if (size > buffer->size - buffer->read_offset) return BUFFER_ERROR;

    memcpy(data, buffer->stream + buffer->read_offset, size);
    buffer->read_offset += size;
    
    return BUFFER_OK;
}

int buffer_add_string(t_buffer *buffer, const char *string) {
    if (!string) return BUFFER_ERROR;
    uint32_t len = strlen(string);
    uint32_t len_net = htonl(len);

    if(buffer_add(buffer, (uint8_t*)&len_net, sizeof(len_net)) == BUFFER_ERROR) return BUFFER_ERROR;
    return buffer_add(buffer, (uint8_t*)string, len + 1);
}

char* buffer_read_string(t_buffer *buffer) {
    if (!buffer) return NULL;
    uint32_t len_net;
    uint32_t old_offset = buffer->read_offset;
    char* string;
    // Read the length of the string first
    if(buffer_read(buffer, (uint8_t*)&len_net, sizeof(len_net)) == BUFFER_ERROR) return NULL;
    
    uint32_t len = ntohl(len_net);
    if (len > MAX_STR_LEN) {
        buffer->read_offset = old_offset;
        return NULL;
    }

    string = malloc(len + 1);
    if(!string) {
        buffer->read_offset = old_offset;
        return NULL;
    }
    // Read the string data
    if(buffer_read(buffer, (uint8_t*)string, len + 1) == BUFFER_ERROR) {
        buffer->read_offset = old_offset;
        free(string);
        return NULL;
    }

    if (string[len] != '\0') {
        buffer->read_offset = old_offset;
        free(string);
        return NULL;
    }

    return string;
}

int buffer_add_ui32(t_buffer *buffer, uint32_t value) {
    uint32_t value_net = htonl(value);
    return buffer_add(buffer, (uint8_t*)&value_net, sizeof(value_net));
}

int buffer_read_ui32(t_buffer *buffer, uint32_t *value_out) {
    uint32_t value_net;
    if (buffer_read(buffer, (uint8_t*)&value_net, sizeof(value_net)) == BUFFER_ERROR) {
        return BUFFER_ERROR;
    }
    *value_out = ntohl(value_net);
    return BUFFER_OK;
}

int buffer_add_ui8(t_buffer *buffer, uint8_t value) {
    return buffer_add(buffer, &value, sizeof(value));
}

int buffer_read_ui8(t_buffer *buffer, uint8_t *value_out) {
    if (buffer_read(buffer, (uint8_t*)value_out, sizeof(uint8_t)) == BUFFER_ERROR) {
        return BUFFER_ERROR;
    }
    return BUFFER_OK;
}

int buffer_seek_read(t_buffer *buffer, uint32_t offset) {
    if (offset > buffer->size) return -1;

    buffer->read_offset = offset;

    return 0;
}

int buffer_seek_write(t_buffer *buffer, uint32_t offset) {
    if (offset > buffer->size) return -1;

    buffer->write_offset = offset;

    return 0;
}

int buffer_resize(t_buffer *buffer, uint32_t new_capacity) {
    if (!buffer) {
        return BUFFER_ERROR; 
    }

    if (new_capacity == 0) {
        buffer_clean(buffer);
        return BUFFER_OK;
    }
    
    uint8_t *new_stream = realloc(buffer->stream, new_capacity);
    if (!new_stream) {
        return BUFFER_ERROR; 
    }
    
    buffer->stream = new_stream;
    buffer->capacity = new_capacity;
    buffer->size = buffer_min_u32(buffer->size, new_capacity);
    buffer->read_offset = buffer_min_u32(buffer->read_offset, new_capacity);
    buffer->write_offset = buffer_min_u32(buffer->write_offset, new_capacity);

    return BUFFER_OK;
}

uint8_t* buffer_get_stream(t_buffer *buffer) {
    return buffer ? buffer->stream : NULL;
}

uint32_t buffer_get_size(t_buffer *buffer) {
    return buffer ? buffer->size : 0;
}
