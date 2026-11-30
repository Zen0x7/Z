/* Generated Zlang bridge declarations. */
#include <stdbool.h>
#include <stdint.h>
#include <zlang/runtime/runtime.h>

#ifndef ZLANG_BRIDGE_HOSTIO_H
#define ZLANG_BRIDGE_HOSTIO_H

#ifndef ZLANG_BRIDGE_SCAFFOLDING_DISABLED
#endif

int32_t host_read_line(zlang_string_t * destination, uint32_t capacity);
int32_t host_read_line_m1(zlang_string_t *, uint32_t);
int32_t host_read_line_m2(zlang_string_t, uint32_t *);
int32_t host_read_line_m3(zlang_string_t *, uint32_t *);
int32_t host_write(zlang_string_t value);
int32_t host_write_m1(zlang_string_t *);
int32_t host_write_i32(int32_t value);
int32_t host_write_i32_m1(int32_t *);
int32_t host_write_range(zlang_string_t value, uint32_t offset, uint32_t count);
int32_t host_write_range_m1(zlang_string_t *, uint32_t, uint32_t);
int32_t host_write_range_m2(zlang_string_t, uint32_t *, uint32_t);
int32_t host_write_range_m3(zlang_string_t *, uint32_t *, uint32_t);
int32_t host_write_range_m4(zlang_string_t, uint32_t, uint32_t *);
int32_t host_write_range_m5(zlang_string_t *, uint32_t, uint32_t *);
int32_t host_write_range_m6(zlang_string_t, uint32_t *, uint32_t *);
int32_t host_write_range_m7(zlang_string_t *, uint32_t *, uint32_t *);
int32_t host_byte(zlang_string_t value, uint32_t index);
int32_t host_byte_m1(zlang_string_t *, uint32_t);
int32_t host_byte_m2(zlang_string_t, uint32_t *);
int32_t host_byte_m3(zlang_string_t *, uint32_t *);

void zlang_hostio_release(void *handle);
#endif
