#include "package.h"
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>

struct t_package {
    op_code op_code;
    t_buffer *buffer;
};

t_package* package_create(op_code operation, t_buffer *buffer)
{
	if(!buffer) return NULL;

	t_package* package = malloc(sizeof(t_package));
	if(!package) return NULL;

	package->op_code = operation;
	package->buffer = buffer;
	
	return package;
}

op_code package_get_op_code(const t_package *package) {
	if(!package) return OP_NONE;
	return package->op_code;
}

t_buffer* package_get_buffer(const t_package *package) {
	if(!package) return NULL;
	return package->buffer;
}

void package_destroy(t_package* package)
{
	if (package)
	{
		buffer_destroy(package->buffer);
		free(package);
	}
}

int package_serialize(t_package* package, uint8_t** out_data, uint32_t* out_size)
{
	if (!package || !out_data || !out_size) return -1;
	uint8_t *stream = buffer_get_stream(package->buffer);
	uint32_t stream_size = buffer_get_size(package->buffer);

	uint8_t wire_opcode = (uint8_t)package->op_code;
	uint32_t net_stream_size = htonl(stream_size);
	uint32_t total_size = sizeof(wire_opcode) + sizeof(uint32_t) + stream_size;
	uint8_t *serialized_data = malloc(total_size);
	if (!serialized_data) return -1;

	uint32_t offset = 0;
	memcpy(serialized_data + offset, &(wire_opcode), sizeof(wire_opcode));
	offset += sizeof(wire_opcode);
	memcpy(serialized_data + offset, &(net_stream_size), sizeof(uint32_t));
	offset += sizeof(uint32_t);
	if (stream_size > 0)
		memcpy(serialized_data + offset, stream, stream_size);
	
	*out_data = serialized_data;
	*out_size = total_size;
	return 0;
}

t_package* package_deserialize(const uint8_t *data, uint32_t size) {
	if (!data) return NULL;

	uint8_t op_code_net;
	uint32_t payload_size_net;
	uint32_t offset = 0;
	uint32_t header_size = sizeof(op_code_net) + sizeof(payload_size_net);

	if (size < header_size) return NULL;

    memcpy(&op_code_net, data + offset, sizeof(op_code_net));
	offset += sizeof(op_code_net);

	op_code op_code = (enum op_code)op_code_net;

	if (op_code >= op_code_types) return NULL;

	memcpy(&payload_size_net, data + offset, sizeof(payload_size_net));
	offset += sizeof(payload_size_net);

	uint32_t payload_size = ntohl(payload_size_net);
	
	if (payload_size > size - header_size) return NULL;

	t_buffer *buffer = buffer_create(payload_size);

	if(!buffer) return NULL;

	if(buffer_add(buffer, data + offset, payload_size) == -1) {
		buffer_destroy(buffer);
		return NULL;
	}

    t_package *package = package_create(op_code, buffer);
    
	if(!package) return NULL;

	return package;
}
