---
title: Types
description: Primitive types, strings, arrays and numeric conversions.
navigation:
  title: Types
---

# Types

Zlang has eight numeric and scalar primitives, plus `arguments`, arrays, views, user-defined types
and native results.

| Zlang | Meaning | Emitted C |
| --- | --- | --- |
| `int32` | signed 32-bit | `int32_t` |
| `uint32` | unsigned 32-bit | `uint32_t` |
| `int64` | signed 64-bit | `int64_t` |
| `uint64` | unsigned 64-bit | `uint64_t` |
| `float` | IEEE-754 binary32 | `float` |
| `double` | IEEE-754 binary64 | `double` |
| `boolean` | `true` or `false` | `bool` |
| `string` | bounded UTF-8 view | `zlang_string_t` |

There is no implicit conversion between numeric types. Use explicit conversion calls. Each call takes one numeric operand; the declarations below appear inside a function.

```zlang
stack int32 a = to_int32(3.75);
stack uint32 b = to_uint32(7);
stack int64 c = to_int64(9U);
stack uint64 d = to_uint64(9U);
stack float e = to_float(7);
stack double f = to_double(7);
```

Conversions to signed integer types truncate floating-point input toward zero. They trap on non-finite input and when the result is out of range. Floating arithmetic follows IEEE-754, so division by zero produces infinity or NaN instead of a Zlang trap.

## Strings and arrays

A string is a non-owning view over bytes. It never allocates. A string built with `+` from a variable declares a capacity with `string[N]`; `zlang` reserves caller-owned storage and copies into it.

An array is fixed-shape. Its capacity is part of its type. Arrays with different extents are different types.

```zlang
stack array[4] int32 values;
stack array[8] string[32] names;
```

See [Declarations](/docs/language/declarations) for declaration syntax.

## The rest of the type system

This guide covers the types the examples need. Each of the following has a normative page:

| Type form | Use |
| --- | --- |
| `struct Base` and `struct Derived : Base` | one base struct, with a vtable when methods are overridden |
| `interface` | a named contract of fields and method signatures |
| `trait` with `use` | method bodies for one or more interfaces |
| `struct<T>` and `function f<T>` | generics with optional `implements { ... }` constraints |
| `variant` with `match` | tagged alternatives; `default` covers the rest |
| `view<T>` | a bounded borrowed window over an array |
| `result_type<T, status_code>` | the value and status pair every standard function returns |
| `array[3] T` in a signature | the parameter shape, checked at every call site |

See [Types and values](/docs/specification/types),
[Functions, methods and traits](/docs/specification/functions) and
[Generic applications](/docs/specification/generics).
