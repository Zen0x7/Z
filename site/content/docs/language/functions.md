---
title: Functions
description: Function syntax, parameter modes and main.
navigation:
  title: Functions
---

# Functions

A function has a name, parameters and an optional return type.

```zlang
function add(clone int32 left, clone int32 right): clone int32 {
    return left + right;
}

function bump(reference int32 value) {
    value += 1;
}
```

Except in `main`, every parameter uses `clone` or `reference`. Add `const` before the mode when the function must not change the value.

- `clone` passes a copy.
- `reference` aliases caller storage and never copies it.
- A reference cannot cross a thread boundary.

A function without a return type emits `void`.

## Return categories

A declared return type states how the value reaches the caller:

```zlang
function add(clone int32 left, clone int32 right): clone int32 {
    return left + right;
}

function borrow_value(): reference int32 {
    static int32 value = 7;
    return value;
}

function make(): int32 {
    unique heap int32 value = 7;
    return move value;
}
```

- `clone T` copies the value into caller-owned storage.
- `reference T` lends storage that outlives the call; the caller binds an alias.
- `T` with `return move expr;` transfers an owned handle into a destination the caller provides.

A value result without `move` is `ZLANG1004`, because the compiler cannot prove who releases the
returned handle. [Functions, methods and traits](/docs/specification/functions) is the normative
reference for the three categories and for ownership masks.

## main

`main` is the program entry point. Its parameters use implicit binding modes, so `clone` and `reference` are not written.

```zlang
function main(): clone int32 {
    return 0;
}
```

With host arguments:

```zlang
function main(int32 argc, arguments argv): clone int32 {
    return 0;
}
```

## Visibility

Zlang has no mutable globals. Functions receive state through parameters. Stateful standard functions receive a runtime context as an extra C argument; `zlang` builds that argument in `main`. The Zlang signature does not include it.
