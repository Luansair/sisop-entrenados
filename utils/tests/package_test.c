#include <cspecs/cspec.h>

#include <net/protocol/package.h>

#include <stdlib.h>
#include <string.h>

context(package) {
    describe("package_serialize / deserialize") {
        it("Roundstrip preserves op_code and payload") {
            uint32_t message = 0xDEADBEEF;
            t_buffer *buffer = buffer_create(sizeof(message));
            buffer_add_ui32(buffer, message);
            t_package *pkg = package_create(OP_MESSAGE, buffer);

            uint8_t *data = NULL;
            uint32_t size = 0;
            should_int(package_serialize(pkg, &data, &size)) be equal to(0);
            should_int(size) be equal to(1 + 4 + 4); // op_code + len + payload

            t_package *pkg2 = package_deserialize(data, size);
            should_ptr(pkg2) not be null;
            should_int(package_get_op_code(pkg2)) be equal to(OP_MESSAGE);

            t_buffer *buffer2 = package_get_buffer(pkg2);
            uint32_t end_msg;
            should_int(buffer_read_ui32(buffer2, &end_msg)) be equal to(0);
            should_int(end_msg) be equal to(0xDEADBEEF);

            free(data);
            package_destroy(pkg);
            package_destroy(pkg2);
        } end
        it("Reject truncated package") {
            uint8_t data[3] = {0x03, 0x00, 0x00};
            should_ptr(package_deserialize(data, 3)) be null;
        } end
        it("Reject unkown op_code") {
            uint8_t data[5] = {0xFF, 0x00, 0x00, 0x00, 0x00};
            should_ptr(package_deserialize(data, 3)) be null;
        } end
    } end
}