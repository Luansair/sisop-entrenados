#include <cspecs/cspec.h>
#include <utils/buffer.h>
#include <stdlib.h>
#include <string.h>

context(buffer) {
    describe("buffer_read") {
        it("Add a string to the buffer then read it") {
            char *string = "This is a text";
            uint32_t len = strlen(string);

            char *result = malloc(len + 1);

            should_ptr(result) not be null;
            if(!result) return;

            t_buffer *buffer = buffer_create(len + 1);

            should_ptr(buffer) not be null;
            if (!buffer) {
                free(result);
                return;
            }

            int add_result = buffer_add(buffer, (uint8_t*)string, len + 1);

            should_int(add_result) be equal to(BUFFER_OK);
            if(add_result == BUFFER_ERROR) {
                free(result);
                buffer_destroy(buffer);
                return;
            }

            int read_result = buffer_read(buffer, (uint8_t*)result, len + 1);

            should_int(read_result) be equal to(BUFFER_OK);
            if(read_result ==  BUFFER_ERROR) {
                free(result);
                buffer_destroy(buffer);
                return;
            }

            should_string(result) be equal to(string);
            free(result);
            buffer_destroy(buffer);
        } end
    } end
    describe("buffer_add_string") {
        it("Add a string then read it") {
            char *string = "Let's add a string.";
            int len = strlen(string);
            char *result = malloc(len + 1);
            t_buffer *buffer = buffer_create(len + 1);

            buffer_add_string(buffer, string);

            buffer_read_string(buffer, result, len+1);
            should_string(result) be equal to(string);
            free(result);
            buffer_destroy(buffer);
        } end
        it("Add a string to a buffer with 0 capacity then add another and finally read it") {
            char *str1 = "Hello ";
            char *str2 = "there!";
            uint32_t result_size = strlen(str1) + strlen(str2) + 1;
            char *result = malloc(result_size);
            t_buffer *buffer = buffer_create(0);

            buffer_add_string(buffer, str1);
            buffer_add_string(buffer, str2);

            buffer_read_string(buffer, result, result_size);
            buffer_read_string(buffer, result + strlen(str1), result_size);
            should_string(result) be equal to("Hello there!");
            free(result);
            buffer_destroy(buffer);
        } end
    } end
}
