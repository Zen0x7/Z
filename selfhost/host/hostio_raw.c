#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int32_t host_read_line_raw(char *destination);
int32_t host_write_raw(const char *value);
int32_t host_write_i32_raw(int32_t value);
int32_t host_write_range_raw(const char *source, uint32_t offset, uint32_t count);

int32_t host_read_line_raw(char *destination) {
    if (destination == NULL) {
        return -1;
    }
    if (fgets(destination, 1024, stdin) == NULL) {
        return -1;
    }
    size_t _length_k = strlen(destination);
    while (_length_k > 0U && (destination[_length_k - 1U] == '\n' ||
                              destination[_length_k - 1U] == '\r')) {
        destination[--_length_k] = '\0';
    }
    return (int32_t)_length_k;
}

int32_t host_write_raw(const char *value) {
    if (value == NULL) {
        return 0;
    }
    return (int32_t)fwrite(value, 1U, strlen(value), stdout);
}

int32_t host_write_i32_raw(int32_t value) {
    char _buffer_k[32];
    const int _length_k = snprintf(_buffer_k, sizeof(_buffer_k), "%d", value);
    return _length_k > 0 ? (int32_t)fwrite(_buffer_k, 1U, (size_t)_length_k, stdout) : 0;
}

int32_t host_write_range_raw(const char *source, uint32_t offset, uint32_t count) {
    if (source == NULL) {
        return -1;
    }
    return (int32_t)fwrite(source + offset, 1U, count, stdout);
}

int32_t host_byte_raw(zlang_string_t value, uint32_t index);

int32_t host_byte_raw(zlang_string_t value, uint32_t index) {
    if (value.data_ == NULL || index >= value.length_) {
        return -1;
    }
    return (int32_t)(unsigned char)value.data_[index];
}
