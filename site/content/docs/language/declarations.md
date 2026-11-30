---
title: Declarations
description: Variables, constants, arrays, structs and enums.
navigation:
  title: Declarations
---

# Declarations

A variable declaration names a type and gives it a value or storage shape. The declarations below appear inside a function.

```zlang
stack int32 total = 1;
stack uint32 limit = 3U;
stack boolean ready = true;
stack string label = "z" + "lang";
stack string[32] bounded = label + " value";
```

Every local needs explicit storage. `stack` is the default choice; `static` lives for the whole
program and `heap` allocates through the replaceable hooks. A `const` declaration cannot be assigned
to. An uninitialized `const` scalar starts at zero.

## Arrays

These array declarations are also function-body excerpts.

```zlang
stack array[4] int32 values;
stack array[5] int32 partial = {1, 2, 3};
stack array[2] string[8] names = {"a", "b"};
```

`array[N]` sets the capacity and a local array always states it. A local `array[]` declaration is
rejected with `ZLANG1004`, "local arrays require explicit extents". An explicit capacity may be
combined with a shorter initializer; the remaining elements start at zero. An initializer longer
than the capacity is reported as `ZLANG3003`.

## Structs and enums

Struct and enum declarations appear at file scope:

```zlang
struct Point {
    int32 x;
    int32 y;
}

enum Color {
    RED,
    GREEN,
    BLUE
}
```

Inside a function, those types name variables and array elements:

```zlang
stack array[4] Point points;
stack Color current = GREEN;
```

Structs and enums declare user types. They can be used as variables, array elements, parameters and
return values. A struct field may declare `unique heap T` or `shared heap T` to own a handle.
