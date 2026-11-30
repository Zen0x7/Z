#include "bridge/hostio.h"

#include <stdio.h>
#include <string.h>

int32_t host_read_line(zlang_string_t *destination, uint32_t capacity) {
    if (destination == NULL || destination->data_ == NULL || capacity == 0U) {
        return -1;
    }
    char *const _data_k = (char *)destination->data_;
    if (fgets(_data_k, (int)capacity, stdin) == NULL) {
        return -1;
    }
    size_t _len_k = strlen(_data_k);
    while (_len_k > 0U && (_data_k[_len_k - 1U] == '\n' ||
                           _data_k[_len_k - 1U] == '\r')) {
        _data_k[--_len_k] = '\0';
    }
    destination->length_ = (uint32_t)_len_k;
    return (int32_t)_len_k;
}

int32_t host_write(zlang_string_t value) {
    if (value.data_ == NULL || value.length_ == 0U) {
        return 0;
    }
    return (int32_t)fwrite((const void *)value.data_, 1U, value.length_, stdout);
}

int32_t host_write_i32(int32_t value) {
    char _buffer_k[32];
    const int _len_k = snprintf(_buffer_k, sizeof(_buffer_k), "%d", value);
    return _len_k > 0 ? (int32_t)fwrite(_buffer_k, 1U, (size_t)_len_k, stdout) : 0;
}

int32_t host_write_range(zlang_string_t value, uint32_t offset, uint32_t count) {
    if (value.data_ == NULL || offset > value.length_ || count > value.length_ - offset) {
        return -1;
    }
    return (int32_t)fwrite((const void *)(value.data_ + offset), 1U, count, stdout);
}

int32_t host_byte(zlang_string_t value, uint32_t index) {
    if (value.data_ == NULL || index >= value.length_) {
        return -1;
    }
    return (int32_t)(unsigned char)value.data_[index];
}
