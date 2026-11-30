---
title: Streams
description: The stable native IO contract shared by every stream backend.
navigation:
  title: Streams
---

# Streams

A stream is a borrowed, trivially copyable handle. It does not own storage, allocate memory or expose
the underlying backend. Zlang code sees one native `stream` type; stdio, memory, sockets, pipes and
hardware backends implement the same contract.

## Operations

The canonical source-level shapes are:

```zlang
read(destination)                        // implicit STDIN, offset 0, full capacity
read(stream, destination, offset, count) // explicit window into the destination
write(value)                             // implicit STDOUT
write(stream, value)                     // borrowed stream
```

`destination` is caller-owned bounded storage. `offset` is the byte position inside that destination
and `count` is the maximum number of bytes transferred in the call. `write` takes the value, not a
window: the stream decides how many bytes it accepts.

Every overload returns `result_type<int32, status_code>` with the transferred byte count.

## Native contract

```c
typedef struct zlang_stream_t {
    const zlang_stream_ops_t *ops_;
    void *state_;
} zlang_stream_t;
```

`ops_` is a constant table with read and write operations. `state_` is caller-owned backend state.
Backends include stdio streams, caller-owned memory buffers, POSIX descriptors, Windows handles,
sockets, pipes and device adapters.

The generic helpers are `zlang_stream_read` and `zlang_stream_write`. They validate arguments,
dispatch through the constant operations table and report status through `zlang_std_status_t`.

## Results

IO results are canonical `result_type<int32, status_code>` values. `value` is the number of bytes transferred.
`code` is `SUCCESS`, `END_OF_INPUT` or `IO_ERROR`. Invalid offsets, null storage and capacity failures
trap.

## Extension rule

A new IO domain must not introduce `read_socket`, `read_serial` or `read_hardware`. It exposes a
constructor that produces a `stream`; the existing `read` and `write` functions do the rest.
