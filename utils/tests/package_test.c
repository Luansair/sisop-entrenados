#include <cspecs/cspec.h>
#include <utils/package.h>
#include <stdlib.h>
#include <string.h>

context(package) {
    describe("package_serialize") {
        it("Add two separate numbers, then serialize") {
            uint8_t buffer[2] = {0xAB, 0xCD};
            t_package* package = package_create(MESSAGE);
            package_add(package, &(buffer[0]), 1);
            package_add(package, &(buffer[1]), 1);
            uint8_t* result = NULL;
            uint32_t size = 0;

            package_serialize(package, &result, &size);
            
            // 9 es por el orden de serializacion: 4 bytes el op_code, 4 bytes el stream_size y 1 byte para el primer numero. 
            // Dado q empieza en 0, el segundo numero esta en la décima pocisión que es 9.
            should_int(result[9]) be equal to(0xCD);
            free(result);
            package_destroy(package);
        } end
    } end
}