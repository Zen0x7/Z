#include "bridge/hostio.h"

#include <stdio.h>
#include <string.h>

static int32_t host_argc_static = 0;
static char **host_argv_static = NULL;
static FILE *host_files_static[16];

void host_set_arguments(int argc, char **argv) {
    host_argc_static = argc;
    host_argv_static = argv;
}

int32_t host_arg_count(void) {
    return host_argc_static;
}

zlang_string_t host_arg_at(int32_t index) {
    if (host_argv_static == NULL || index < 0 || index >= host_argc_static) {
        return (zlang_string_t){"", 0U};
    }
    const char *const _value_k = host_argv_static[index];
    return (zlang_string_t){_value_k, (uint32_t)strlen(_value_k)};
}

int32_t host_open(zlang_string_t path) {
    char _buffer_k[1024];
    if (path.data_ == NULL || path.length_ == 0U || path.length_ >= sizeof(_buffer_k)) {
        return -1;
    }
    memcpy(_buffer_k, path.data_, path.length_);
    _buffer_k[path.length_] = '\0';
    for (int32_t _slot_k = 0; _slot_k < 16; ++_slot_k) {
        if (host_files_static[_slot_k] == NULL) {
            host_files_static[_slot_k] = fopen(_buffer_k, "rb");
            return host_files_static[_slot_k] != NULL ? _slot_k : -1;
        }
    }
    return -1;
}

int32_t host_close(int32_t handle) {
    if (handle < 0 || handle >= 16 || host_files_static[handle] == NULL) {
        return -1;
    }
    (void)fclose(host_files_static[handle]);
    host_files_static[handle] = NULL;
    return 0;
}

int32_t host_read_line(int32_t handle, zlang_string_t *destination, uint32_t capacity) {
    if (handle < 0 || handle >= 16 || host_files_static[handle] == NULL) {
        return -1;
    }
    if (destination == NULL || destination->data_ == NULL || capacity == 0U) {
        return -1;
    }
    char *const _data_k = (char *)destination->data_;
    if (fgets(_data_k, (int)capacity, host_files_static[handle]) == NULL) {
        return -1;
    }
    size_t _len_k = strlen(_data_k);
    while (_len_k > 0U && (_data_k[_len_k - 1U] == '\n' || _data_k[_len_k - 1U] == '\r')) {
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

uint32_t host_string_length(zlang_string_t value) {
    return value.length_;
}

int32_t host_error(zlang_string_t value) {
    if (value.data_ == NULL || value.length_ == 0U) {
        return 0;
    }
    return (int32_t)fwrite((const void *)value.data_, 1U, value.length_, stderr);
}

int32_t host_error_i32(int32_t value) {
    char _buffer_k[32];
    const int _len_k = snprintf(_buffer_k, sizeof(_buffer_k), "%d", value);
    return _len_k > 0 ? (int32_t)fwrite(_buffer_k, 1U, (size_t)_len_k, stderr) : 0;
}
