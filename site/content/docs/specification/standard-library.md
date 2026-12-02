---
title: Imports and the standard library
description: Canonical domains, activation macros and native result parity.
navigation:
  title: Standard library
---

# Imports and the standard library

## Import model

```zlang
import { write } from "@std/io";
```

Imports are explicit and name-based. A standard import uses a canonical `@std/<domain>` specifier. The compiler activates only the runtime headers and functions that the imported names need. Each function activates one macro in the generated C.

User modules use relative paths or `@alias/...` paths declared in `zlang.yaml`. Cyclic imports and paths that escape the module root are rejected. A legacy bare-domain import such as `"random"` is rejected.

## Domains

| Domain | Purpose |
| --- | --- |
| `@std/io` | bounded output and bounded input |
| `@std/math` | scalar numeric functions |
| `@std/random` | deterministic generators |
| `@std/strings` | bounded string views |
| `@std/program_options` | host argument views |
| `@stdlib/concurrent` | explicit execution handles and tasks |

Output uses `write` from `@std/io`. There is no built-in `print`. `read` and `read_line` take a mutable bounded string and report transferred byte counts in a result. Standard stateful functions share one internal runtime context; Zlang source never exposes it.

## Native result parity

`result_type<T, status_code>` applications map to canonical C layouts in `<zlang/standard/result/result.h>`. The compiler registry, the public header and the documentation must agree for every native function. A change to one of the three requires a review of the other two.

Native results introduce no allocation, formatting or reflection. Every registered function in `@std/io`, `@std/math`, `@std/program_options`, `@std/random`, `@std/strings` and `@stdlib/concurrent` returns `result_type<T, status_code>`. `T` is the function's obvious ideal value, `code` carries the `status_code`, and `what` is a bounded read-only message view. Pure and total functions return `STATUS_SUCCESS` on valid input. Programmer and resource errors remain traps; a trapped function does not return.

`read` and `read_line` have two overloads. The convenience overload reads from implicit `STDIN` at offset `0` into a caller-owned destination with its declared capacity. The explicit overload takes a borrowed stream and a bounded offset/count window. Both return `result_type<int32, status_code>` whose `value` is the number of bytes transferred. `read` copies raw bytes and keeps a newline when it fits the window; `read_line` stops at a newline and drops the delimiter. Neither overload copies buffer bytes into new storage.

Parameter modes are unchanged: `clone` copies scalars or trivial descriptors (a cloned `string` copies its descriptor, not its bytes, and a cloned `stream` copies a borrowed handle), `reference` is a mutable caller-owned destination, and `reference const ` is a borrowed view that is not mutated.

Result capabilities are opt-in at compile time. `time()` reads elapsed nanoseconds from results
returned by registered functions; it returns `0` and performs no clock read when
`ZLANG_STD_RESULT_TIMING` is disabled. `dump()` returns a bounded canonical string containing
metadata, payload and elapsed time; it returns the empty view when `ZLANG_STD_RESULT_DUMP` is
disabled. Both capabilities are properties of the result envelope, so every registered standard
library function exposes them without a second return shape. A user-defined `T` must implement
`dump(): string` before a result carrying `T` can be dumped.

## Concurrent domain

`import { thread, spawn, executor, strand, post, work_guard, make_strand, after } from
"@stdlib/concurrent";` exposes the explicit execution model. Executors are posting targets; threads
are the only joinable handles; strands serialize posts; timers post handlers back to an executor.
All concurrent constructors and operations return `result_type<T, status_code>`; `join`, `post` and
`after` return `result_type<void, status_code>`.
