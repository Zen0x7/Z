/* Generated Zlang bridge declarations. */
#include <stdbool.h>
#include <stdint.h>
#include <zlang/runtime/runtime.h>

#ifndef ZLANG_BRIDGE_HOSTIO_H
#define ZLANG_BRIDGE_HOSTIO_H

#ifndef ZLANG_BRIDGE_SCAFFOLDING_DISABLED
#endif

int32_t host_arg_count(void);
zlang_string_t host_arg_at(int32_t index);
zlang_string_t host_arg_at_m1(int32_t *);
int32_t host_open(zlang_string_t path);
int32_t host_open_m1(zlang_string_t *);
int32_t host_close(int32_t handle);
int32_t host_close_m1(int32_t *);
int32_t host_read_line(int32_t handle, zlang_string_t * destination, uint32_t capacity);
int32_t host_read_line_m1(int32_t *, zlang_string_t, uint32_t);
int32_t host_read_line_m2(int32_t, zlang_string_t *, uint32_t);
int32_t host_read_line_m3(int32_t *, zlang_string_t *, uint32_t);
int32_t host_read_line_m4(int32_t, zlang_string_t, uint32_t *);
int32_t host_read_line_m5(int32_t *, zlang_string_t, uint32_t *);
int32_t host_read_line_m6(int32_t, zlang_string_t *, uint32_t *);
int32_t host_read_line_m7(int32_t *, zlang_string_t *, uint32_t *);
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
int32_t host_error(zlang_string_t value);
int32_t host_error_m1(zlang_string_t *);
int32_t host_error_i32(int32_t value);
int32_t host_error_i32_m1(int32_t *);
int32_t host_byte(zlang_string_t value, uint32_t index);
int32_t host_byte_m1(zlang_string_t *, uint32_t);
int32_t host_byte_m2(zlang_string_t, uint32_t *);
int32_t host_byte_m3(zlang_string_t *, uint32_t *);
uint32_t host_string_length(zlang_string_t value);
uint32_t host_string_length_m1(zlang_string_t *);

void zlang_hostio_release(void *handle);
#endif
