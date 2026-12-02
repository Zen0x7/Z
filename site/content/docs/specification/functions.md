---
title: Functions, methods and traits
description: Parameter modes, methods, single inheritance and static traits.
navigation:
  title: Functions and methods
---

# Functions, methods and traits

## Functions

```zlang
function <name>(<parameter-list>): <return-type> {
    <statements>
}
```

A parameter is `<const?> <mode> <type> <name>`, where `<mode>` is `clone` or `reference`. Every parameter must state a mode.

```zlang
function add(clone int32 left, clone int32 right): clone int32 {
    return left + right;
}
```

`clone` passes a value copy. Mutation affects only the local parameter. `reference` passes an alias to the caller's lvalue; mutation is visible to the caller. `clone const ` is a read-only copy and `reference const ` is a read-only alias. A mutable `reference` cannot bind a const argument, and reference arguments must be lvalues. References cannot be stored or returned.

A `reference` parameter of a small value type with no mutational purpose produces `ZLANG3004`. A mutable reference is warned about when the body never mutates it; `reference const ` to a scalar, string or enum is always warned about. Mutated references and references to structs are accepted.

A function with no return type emits `void`. A function with no parameters emits `(void)` in C, and unused parameters receive `(void)` guards. User functions are declared before their definitions, so a function may call one defined later. Functions have no access to mutable globals, because Zlang has none.

Parameter and return types spell their element type. Views use `view<T>`.

An array signature states its shape, `array[3] int32`, in a parameter or a return:

- The shape is part of the contract. The function has exactly one body, its C signature uses the
  canonical shape type of the language, and every call site must pass an array of that exact rank and
  extent (`ZLANG2004: call argument shape does not match the parameter shape`).
- A `reference` parameter receives a pointer to that shape.
- `array<T>` is not a signature form. It would let the call sites pick the shape, which turns one
  declaration into several emitted bodies and makes a function with no call site impossible to emit
  (`ZLANG1004: an array signature states its shape: array[N] T`).

```zlang
function sum(clone array[3] int32 values): clone int32 { ... }        // one body
function grid(clone array[2][3] int32 cells): clone int32 { ... }     // two dimensions
function first(clone view<int32> window): clone int32 { ... }
```

A parameter may state `stack` before its binding mode. The qualifier is a contract, not a C storage
class: it promises the argument is a stack value, and it makes the stack limit a rule the signature
can be checked against, so an oversized parameter fails at the declaration instead of at every call
site.

```zlang
function total(clone stack int32 first, clone const stack int32 second): clone int32 {
    return first + second;
}
```

A `stack` parameter larger than the stack limit is `ZLANG3006: stack parameter exceeds the stack
limit`. An array parameter is exempt because its extent is a shape, not a value size.

```zlang
function sum(clone array[3] int32 values): clone int32 { ... }
function first(clone view<int32> window): clone int32 { ... }
```

A result category is part of the function contract. `reference T` emits a C pointer and callers bind
an alias; `clone string` copies bytes into caller-owned bounded storage; `move` transfers ownership
of a value, not a byte-for-byte copy.

`move` is valid in three forms. A value result uses `return move expr;` with destination-passing:
the caller allocates the destination and the callee writes directly into it, so no intermediate copy
is emitted. A heap binding transfers its handle with `heap T b = move a;` or `b = move a;`; the
source becomes moved-from and can be assigned again. A call transfers ownership when the caller
writes `f(move x)`; the public parameter mode stays `clone` or `reference`.

At a call site, each `move` argument sets a bit in an ownership mask. The compiler emits only the
reachable variants, each with its own C body: moved parameters are `T *` owned handles, other
parameters keep their declared mode, and lifetime cleanup is planned per variant. A function with no
`move` call sites emits only the base variant. When a moved parameter is returned into a `heap`
binding, an additional `_h` variant uses `T **app_return` and transfers the handle instead of
copying the value. Releases are planned only after the owner exists and only on exits inside the
declaring scope, moved source handles are nulled after transfer so every path can release safely,
moving the same handle twice in one call is `ZLANG3010`, and control flow that re-enters heap
storage lifetime is `ZLANG3011`.

`move` is invalid between inline stack bindings. `stack T b = move a;` and `b = move a;` are
`ZLANG3010`: a stack object has no handle to transfer, so copying its bytes would be a `clone` and
aliasing its slot would prevent independent reuse of the source. Use `clone` or ordinary assignment
for an independent copy.

```zlang
function copy_value(): clone string { ... }        // plain return copies
function borrow_value(): reference string { ... }   // plain return borrows
function move_value(): clone string { ... }               // requires return move expr
```

`clone` and `reference` use a plain `return expr;`. A value result uses `return move expr;`.

A `clone string` result writes into storage the caller owns, so the receiving declaration must carry a
capacity and the buffer is passed as the destination:

```zlang
import { write } from "@std/io";

function label(): clone string {
    return "done";
}

function main(): clone int32 {
    stack string[32] name = label();
    write(name);
    return 0;
}
```

`stack string name = label();` has no buffer to fill and reports `ZLANG1004: a clone string result
needs a destination buffer; declare the receiver as string[N]`. The same rule applies to a call used
as an argument: a `clone string` result cannot be passed on directly, because the callee needs a
destination that outlives the call.
`ZLANG3007` is reserved for a future `heap -> static` downgrade warning; it does not turn an inline
stack copy into a move.

## Methods

```zlang
struct Counter {
    stack int32 value;

    constructor(clone int32 initial) {
        value = initial;
    }

    function increment(): clone int32 {
        value += 1;
        return value;
    }

    static function zero(): clone Counter {
        return Counter(0);
    }
}
```

Inside a constructor or instance method, fields are referenced without an explicit receiver, or through `self.field`. The emitter supplies `self` in generated C. `self.method()` calls a method on the implicit receiver and is unavailable in `static function`. Instance calls from another value use `value.method()` and static calls use `Struct.method()`. Compound assignment accepts a scalar lvalue, including `self.field`, `value.field` and `array[index]`, with the same checked arithmetic as a variable. A method name cannot collide with a field name.

## Inheritance

```zlang
struct Square : Shape {
    int32 side;
}
```

The base is the first C subobject of the derived struct. A derived value can be used where a base value or `reference Base` is expected. The reverse conversion is rejected. Arrays keep their exact element types and do not participate in inheritance.

Instance methods are virtual by default. A polymorphic hierarchy emits one internal vtable type and one vtable instance per concrete struct. The root subobject carries an internal type tag and vtable pointer. A call through a base receiver uses the vtable slot for the method name. The emitter derives dispatch metadata from the AST, so it has no fixed vtable or type-tag capacity. No dynamic allocation is introduced.

## Traits

```zlang
interface Named {
    stack int32 value;
    function label(): int32;
}

trait NamedTrait requires Named {
    function label(): clone int32 {
        return self.value;
    }
}

struct Shape implements Named {
    use NamedTrait;

    stack int32 value;
}
```

An interface declares a named contract of fields and method signatures. A trait requires one or more interfaces and supplies method bodies. A struct declares `implements` interfaces and opts into behavior with `use`. The compiler checks that every implemented interface field and method exists directly or through a used trait, and that every required interface is implemented. Trait methods become concrete methods of the using struct and are called directly. They do not use the vtable and cannot override inherited methods. Trait method collisions and invalid overrides are rejected.

## Generic functions

A top-level function may declare type parameters and be applied to concrete type arguments. Generic functions must have flat bodies. See [Generics](/docs/specification/generics) for the full contract.

## Native bridge

A native library declares its API with bodiless functions in its configured `src` files:

```zlang
function abs(clone int32 value): int32;
```

The consumer imports the export:

```zlang
import { abs } from "@native/math";
```

`zlang` generates one C signature per export in the library bridge header. `clone` parameters are
passed by value and `reference` parameters are borrowed pointers. Native code must not retain a
borrowed pointer after the call. `move` is not a native parameter mode. See
[Interoperability](/docs/specification/interoperability).

## Recursion

Self-recursion is explicit with `recursive function`. The annotation does not relax move, borrow or
release rules. A recursive call consumes a `unique` argument exactly like any other call.
