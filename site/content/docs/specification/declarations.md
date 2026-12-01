---
title: Declarations and storage
description: Variables, constants, initializers, imports and compile-time storage.
navigation:
  title: Declarations and storage
---

# Declarations and storage

## Variables

```zlang
function main(): clone int32 {
    stack int32 total = 1;
    static uint32 limit = 3U;
    unique heap int32 counter = 7;
    const stack boolean ready = true;
    stack int32 bonus = ready ? 1 : 0;
    return total + to_int32(limit) + counter + bonus;
}
```

Every local declaration states its storage explicitly. `auto` infers only the type, never the
storage. The compiler resolves the type before planning storage and emits the concrete C type. An
`auto` declaration needs an initializer:

```zlang
import { abs } from "@std/math";

function main(): clone int32 {
    stack int32 seed = 7;
    stack auto copy = seed;
    stack result_type<auto, status_code> magnitude = abs(-7);
    return copy + magnitude.get();
}
```

Scalars without an initializer are zero-initialized. A bounded string without an initializer is
empty. An initializer must match the declared type. Shadowing and redeclaration in the same or an
inner scope are diagnostics. Assignment to a `const` declaration is rejected.

## Arrays and bounded strings

```zlang
function main(): clone int32 {
    stack array[4] int32 values = {1, 2, 3};
    stack array[2] string[8] names = {"a", "b"};
    stack array[2][3] unique heap int32 slots;
    return values[0];
}
```

An unbounded array needs either an explicit extent or a non-empty initializer. A too-long
initializer is `ZLANG3003`; an explicit extent larger than the initializer is a warning. Variable
string concatenation requires an explicit capacity and traps on overflow. The compiler folds
literal-only concatenation into one emitted literal.

Extended array syntax has two storage positions:

```zlang
<outer-storage> array[N]...[M] <element-storage> T name;
```

The outer qualifier describes the array object. The element qualifier describes each slot and may
only be `stack` or `heap`. Supported combinations are `stack`/`heap` and `heap`/`heap`; `static`
and `thread_local` owning slots are rejected because they have no deterministic release point.
Nested ranks are flattened in row-major order. Cleanup releases every live slot before releasing a
heap array block.

## Storage plan

| Storage | Emitted C | Lifetime |
| --- | --- | --- |
| `stack` | automatic local | enclosing block |
| `static` | `static` object with internal linkage | whole program |
| `static("name")` | slot in a named static container | whole program |
| `thread_local` | `_Thread_local` or platform TLS | thread |
| `thread_local("name")` | named TLS container | thread |
| `heap` | allocator handle through `ZLANG_ALLOCATE`/`ZLANG_RELEASE` | planned ownership |

`thread_local` cannot be combined with `static`, `static("name")` or `heap`. Heap elements are
forbidden in thread-local storage. A declaration above `ZLANG_DEFAULT_STACK_LIMIT` is
`ZLANG3006`.

Heap ownership is static. `heap T b = move a;` transfers the handle, marks `a` moved-from and
leaves one release on the owning exit path. Reassigning `a` restores it. `array[N] heap T` gives
each slot its own handle; `slot[i] = move value` transfers ownership and cleanup skips null slots.
Illegal moves are `ZLANG3010`; control flow that re-enters a heap lifetime is `ZLANG3011`.

## Concurrency types

`mutex`, `shared_mutex`, `atomic_int32`, `atomic_uint32`, `atomic_int64` and `atomic_uint64` are
built-in storage-capable types. They always need explicit storage. A `mutex` supports exclusive
locking; a `shared_mutex` supports both `unique_lock` and `shared_lock`.

`thread`, `executor`, `strand`, `timer` and `work_guard` are opaque execution handles imported from
`@stdlib/concurrent`. Only a `thread` is joinable. `spawn` returns `result_type<thread, status_code>`;
the other constructors return their own `result_type<..., status_code>`.

## Imports

```zlang
import { write } from "@std/io";
import { base } from "@lib/config";
import { add } from "@app/math";
```

`@std/<domain>` activates a standard-library function. Relative and `@alias/...` specifiers resolve
Zlang modules through the project root and `zlang.yaml`; `@app/...` is built in. Imports activate
activation macros or bind a named declaration from another module. Cyclic imports and paths that
escape the project root are rejected. See [Modules and limits](/docs/compiler/modules).

## Native declarations

A bodiless function declaration is a native bridge export:

```zlang
import { my_add } from "@native/my_math";
```

`from` always takes a quoted string. See [Interoperability](/docs/specification/interoperability)
for the `zlang.yaml` contract and the generated bridge files.

## Heap ownership modifiers

Every `heap` declaration states its ownership explicitly. `unique heap` is the default owner with
move-only transfer. `shared heap` uses an atomic control block with `shared_ptr`-like semantics:
copying a shared handle increments the count and each scope exit decrements it. The last release
frees the block.

```zlang
function main(): clone int32 {
    unique heap int32 owned = 7;
    shared heap int32 counted = 7;
    shared heap int32 alias = counted;
    return owned + alias;
}
```

Writing `heap T value` without `unique` or `shared` is an error (`ZLANG3021`). The modifiers apply
to heap storage and heap array elements; `stack`, `static` and `thread_local` are unchanged.

## Recursive functions

A function that calls itself must carry the `recursive` annotation:

```zlang
recursive function countdown(clone uint32 value): clone uint32 {
    if (value == 0U) {
        return 0U;
    }
    return countdown(value - 1U);
}
```

Ownership rules are unchanged inside a recursive function.
