---
title: Types and values
description: Primitive types, strings, arrays, user types, generics and native results.
navigation:
  title: Types and values
---

# Types and values

Zlang has scalar primitives, fixed arrays, user-defined types, named interface contracts and a closed family of native results.

## Primitive types

| Zlang | Meaning | Emitted C |
| --- | --- | --- |
| `int32` | signed 32-bit | `int32_t` |
| `uint32` | unsigned 32-bit | `uint32_t` |
| `int64` | signed 64-bit | `int64_t` |
| `uint64` | unsigned 64-bit | `uint64_t` |
| `float` | IEEE-754 binary32 | `float` |
| `double` | IEEE-754 binary64 | `double` |
| `boolean` | `true` or `false` | `bool` |
| `string` | non-owning UTF-8 byte view | `zlang_string_t` |
| `arguments` | host argument view | `zlang_arguments_t` |

A string has a pointer to its first byte and a byte length. A string literal is interned by the compiler and emitted in read-only storage. String `==` and `!=` compare content through the runtime helper. String ordering is rejected.

The `arguments` type appears in `main` and in `@std/program_options` functions. It borrows host-owned memory and cannot be constructed in Zlang source.

## Arrays

A local array declaration is written as `array[<capacity>] <type>`. Capacity is part of the type, not a dynamic property. A function signature states the same shape, `array[<extent>] <type>`, so the declaration and the function agree and the emitted C has one body per declaration.

```zlang
stack array[4] int32 values;
stack array[8] string[32] names;

function sum(clone array[3] int32 values): clone int32 { ... }
```

The capacity must be a positive int32 literal. A brace initializer may infer the capacity from its element count. An explicit capacity may be combined with a shorter initializer; the capacity stays unchanged and the remaining elements are zero-filled.

An array has no logical length and no append operation. `length(values)` returns its fixed capacity as `uint32`. Every index is checked against that capacity. Arrays with different extents are different types, and arrays do not participate in inheritance.

## Numeric rules

There is no implicit conversion between numeric types, or between numeric types and `boolean`. Binary arithmetic and comparisons require both operands to have exactly the same type. Explicit conversion calls take exactly one numeric operand:

```zlang
function main(): clone int32 {
    stack int32 a = to_int32(3.75);
    stack uint32 b = to_uint32(7);
    stack int64 c = to_int64(9U);
    stack uint64 d = to_uint64(9U);
    stack float e = to_float(7);
    stack double f = to_double(7);
    return a + to_int32(b) + to_int32(c) + to_int32(d) + to_int32(e) + to_int32(f);
}
```

Conversions to signed integer types truncate floating-point input toward zero. They trap on non-finite input and when the result is out of range. Floating arithmetic follows IEEE-754, so division by zero produces infinity or NaN instead of a Zlang trap. The `%` operator accepts only integral types. Bitwise `&`, `|`, `^` and `~` accept integral operands. Shifts accept an integral left operand and a `uint32` count. Unary negation of `int32` and `int64` traps on the signed minimum value.

## User-defined types

A struct type matches only the same user-defined name, including in parameters, returns and initializers. A struct declares fields, one constructor, instance methods and `static function` methods. It may declare `implements` interfaces and `use` traits inside its body. A plain scalar or enum field may be declared `heap T` to own a handle; moving a heap value into that field transfers ownership and the field is released when its owner leaves scope. An interface declares fields and method signatures as a named contract. An enum declares named constants and emits named C constants.

Native structures are implemented in C and exposed through the generated bridge. Zlang source has no C struct declarations. Atomic scalars use `atomic_int32`, `atomic_uint32`, `atomic_int64` and `atomic_uint64`. `mutex` declares an exclusive C11 spin lock; `shared_mutex` declares a C11 reader/writer lock used by `unique_lock` and `shared_lock`; `thread` is the only joinable handle; `executor`, `strand`, `timer` and `work_guard` are opaque
posting handles for scheduled work. All of them are imported from `@stdlib/concurrent` and created
through constructors that return `result_type<..., status_code>`.

A derived struct may be used where its base struct or `reference Base` is expected. The reverse conversion is rejected. See [Functions, methods and traits](/docs/specification/functions) for method and inheritance rules.

## Generic applications

A generic declaration lists type parameters after its name, and an application supplies concrete type arguments:

```zlang
struct Pair<T, U> {
    T first;
    U second;
}

Pair<int32, boolean> pair;
int32 value = identity<int32>(pair.first);
```

A declaration may list up to four type parameters. An application may pass up to four concrete type arguments. Nested type arguments are not part of the language. Each application is monomorphized into a concrete C11 type or function. No runtime generic representation, heap allocation or reflection is emitted.

## Native results

`result_type<T, status_code>` is a closed native generic family. Registered standard-library applications use native payloads. Source programs may declare `result_type<T, status_code>` for a user struct `T` only when `T` implements `dump(): string`. `T` is the ideal value and `status_code` is the error code. A function with no payload uses `result_type<void, status_code>`. Every result exposes `code`, `what` and, for non-void payloads, `value`.

| Constant | Meaning |
| --- | --- |
| `STATUS_SUCCESS` | success |
| `STATUS_END_OF_INPUT` | end of input |
| `STATUS_IO_ERROR` | input/output failure |
| `STATUS_INVALID_ARGUMENT` | invalid argument |
| `STATUS_CAPACITY` | capacity exceeded |

The compiler maps native applications to the layouts in `<zlang/standard/result/result.h>` and emits a concrete C11 typedef for user payload applications. `what` is a read-only view of a fixed literal message. No allocation or runtime formatting is performed unless `dump()` is compiled in. Since Zlang 0.37 every registered standard library function returns `result_type<T, status_code>`; `T` is its obvious ideal value, pure and total functions report `STATUS_SUCCESS` for valid input, and programmer and resource errors remain traps.

## Result capabilities

`result_type<T, status_code>` is a stable envelope, not only an error wrapper. Optional
capabilities are selected by compile-time flags:

| Method | Result | Disabled behavior |
| --- | --- | --- |
| `time()` | `uint64` elapsed nanoseconds | returns `0` without reading a clock |
| `dump()` | bounded canonical `string` view | returns the empty view |

`ZLANG_STD_RESULT_TIMING` adds elapsed-time state and instruments registered standard library
calls. `ZLANG_STD_RESULT_DUMP` adds bounded storage for `dump()`. Neither capability allocates.
`dump()` includes `code`, `what`, the payload and elapsed time. A user-defined `T` must implement
`dump(): string` before `result_type<T, status_code>.dump()` is valid.

## Bounded views

```zlang
function main(): clone int32 {
    stack array[8] int32 data = {1, 2, 3, 4};
    stack view<int32> window = to_view(data, 1U, 3U);
    return window[0];
}
```

`to_view(source, offset, count)` creates a bounded borrowed window over a rank-one array. The source
array and its storage remain owned by the caller. `offset` and `count` are `uint32`; the pair is
trapped if it exceeds the source capacity. Reading and writing `window[index]` use the same
bounds-checked element access as arrays. A view can be passed by `clone` to a function that declares a
`view<T>` parameter. A view cannot be stored in a struct or returned from a function.

A `const view<T>` is read-only. It can borrow a mutable or const array, but indexed writes are
rejected. A const view cannot initialize or bind a mutable view. A const array can only be the source
of a const view.

## Tagged variants

A variant is a closed tagged union with named constructors and flat payload fields:

```zlang
variant Shape = Circle(int32 radius)
              | Rect(int32 width, int32 height);
```

Constructors produce a variant value. `match` can destructure payloads:

```zlang
return match (shape) {
    Circle(radius) => radius * radius,
    Rect(width, height) => width * height,
    default => 0
};
```

The runtime representation is an internal tag plus a C11 union. No vtable or runtime name lookup is
emitted, and a variant value copied between scopes copies its tag and payload. Variant payload fields
are scalar or enum values, so a variant never owns memory.

A variant value can be stored on the heap with any ownership kind:

```zlang
unique heap Shape pending = Circle(2);
shared heap Shape shared = Rect(3, 4);
```

A shared variant block carries no destructor, because the payload cannot own anything. `match` reads
the variant through its handle, and the variant type may be declared after the struct or function
that names it.

A `match` over a variant is exhaustive when every constructor has an arm. Exhaustive variant
matches may omit `default`. A missing constructor is `ZLANG2007`; `default` that hides an uncovered
constructor is `ZLANG2008`. `default` remains the catch-all spelling for non-variant selectors and
must be the final arm.
