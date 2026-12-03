---
title: Migrating to 0.51
description: The breaking changes between 0.50 and 0.51, and what to write instead.
navigation:
  title: Migrating to 0.51
---

# Migrating to 0.51

0.51 makes the signature say what the compiler used to infer. Three changes break existing sources;
everything else is additive.

## An array signature states its shape

`array<T>` is gone from signatures. A parameter or a return spells the same shape a local declaration
does, so the function is emitted once and every call site is checked against that shape.

```zlang
// 0.50
function stamp(clone array<int32> source): clone array<int32> { ... }

// 0.51
function stamp(clone array[2][3] int32 source): clone array[2][3] int32 { ... }
```

`array<T>` now reports `ZLANG1004: an array signature states its shape: array[N] T`. This also retires
`ZLANG3001: cannot infer function array shape`: a function no longer needs a call site to state its
shape, so a library function taking an array can be declared on its own.

A call site must pass the same rank and extent (`ZLANG2004: call argument shape does not match the
parameter shape`), and an array of `unique heap` elements does not bind a plain-element shape.

## The binding mode comes first in a parameter

A parameter reads as `clone` or `reference` followed by the same tail a declaration has: `const`,
storage, type and name. `const` and `stack` moved behind the mode.

```zlang
// 0.50
function read(const clone Point point, const stack clone int32 value) { ... }

// 0.51
function read(clone const Point point, clone const stack int32 value) { ... }
```

`stack` is a contract: a `stack` parameter larger than the stack limit is
`ZLANG3006: stack parameter exceeds the stack limit`, reported at the declaration.

## Ownership in the signature

`unique` and `shared` ownership can now be part of a parameter, which is what removes the
call-site-specialized variants: the declaration fixes which body is emitted.

```zlang
function take(clone unique heap Leaf leaf): clone int32 { ... }   // the callee owns it
function peek(clone shared heap Leaf leaf): clone int32 { ... }   // the callee keeps one reference
```

- `clone unique heap T`: the call site must write `move` (`ZLANG3010: a clone unique heap parameter
  takes ownership; pass move`). The caller's handle is nulled before the releases run.
- `clone shared heap T`: the call site retains before the call and the callee releases at exit, so the
  caller keeps its own handle. Writing `move` there is an error: a shared handle is retained, not moved.
- `reference <kind> heap T`: a borrow. The callee neither retains nor releases, and cannot store it.
- `clone weak heap T` is **not implemented**: `ZLANG1004: a weak heap parameter is not implemented;
  take a shared heap parameter instead`.

Parameters without a declared ownership keep the old behaviour, including `move` as an optimisation
the compiler specializes at the call site.

## Additive in 0.51

- `--emit-ast` writes the parsed program as JSON.
- `zlang check` and `--emit-c` accept exactly the same programs.
- A literal index past a declared extent is a compile-time diagnostic
  (`ZLANG3001: literal index exceeds the declared array extent`), for reads and writes.
- Clone and destroy helpers are emitted only when a call site needs them, and an aggregate that
  embeds another owning aggregate by value keeps the reference count right.
- `ZLANG3024` reports a struct that contains itself by value instead of failing inside the planner.

## See also

- [Diagnostics](/docs/specification/diagnostics)
- [Emitted C](/docs/compiler/emitted-c)
- [Ownership](/docs/language/ownership)
