---
title: Storage and ownership
description: Where a value lives, when it is copied, and who releases it.
navigation:
  title: Storage and ownership
---

# Storage and ownership

Every declaration states where its value lives. The compiler resolves that decision before it emits
C, so storage never depends on how the program runs.

## Storage

| Storage | Lifetime | Notes |
| --- | --- | --- |
| `stack` | the enclosing block | the default choice for locals |
| `static` | the whole program | one object with internal linkage |
| `static("name")` | the whole program | a slot in a named static container |
| `thread_local` | the current thread | never combined with `static` or `heap` |
| `heap` | until its owner releases it | needs `unique`, `shared` or `weak` |

```zlang
function main(): clone int32 {
    stack int32 total = 1;
    static uint32 calls = 0U;
    calls += 1U;
    return total;
}
```

A `stack` declaration larger than the stack limit is rejected with `ZLANG3006`. The compiler never
promotes a declaration behind your back.

## Heap ownership

A heap value names its ownership kind. `unique` is move-only; `shared` keeps an atomic reference
count; `weak` observes a `shared` value without keeping it alive.

```zlang
function main(): clone int32 {
    unique heap int32 counter = 7;
    shared heap int32 counted = 7;
    shared heap int32 alias = counted;
    weak heap int32 borrowed = counted;
    return counter + alias;
}
```

Writing `heap T` without a kind is `ZLANG3021`. The kind applies to heap scalars and to heap array
elements.

`weak` follows `std::weak_ptr`: it keeps the control block alive without keeping the payload alive,
and it never releases the payload. Assigning one weak handle to another retains the weak count, and
leaving scope releases it. The block is freed when the last strong and the last weak reference are
gone.

## Moving

`move` transfers ownership instead of copying bytes.

```zlang
function transfer(clone int32 value): int32 {
    return move value;
}

function main(): clone int32 {
    unique heap int32 seed = 7;
    unique heap int32 moved = transfer(move seed);
    return moved;
}
```

- `heap T b = move a;` transfers the handle and nulls the source.
- `f(move x)` transfers an argument; the compiler emits the ownership-mask variant it needs.
- `stack T b = move a;` is `ZLANG3010`: a stack object has no handle to transfer.
- A transfer that would need a copy instead is the warning `ZLANG3007`.

## Views

## Heap aggregates

A struct or a scalar can live on the heap. A constructor call builds the value and the compiler
stores it behind the handle:

```zlang
struct Parent {
    int32 value;
    constructor(clone int32 value) {
        self.value = value;
    }
}

struct Child {
    int32 value;
    weak heap Parent parent;
    constructor(clone int32 value) {
        self.value = value;
    }
}

function main(): clone int32 {
    shared heap Parent parent = Parent(1);
    shared heap Child child = Child(2);
    child.parent = parent;
    weak heap Parent borrowed = child.parent;
    stack result_type<shared Parent, status_code> upgraded = borrowed.upgrade();
    shared heap Parent strong = upgraded.get();
    stack int32 result = -1;
    if (upgraded.is_ok()) {
        result = strong.value;
    }
    return result;
}
```

A `shared` aggregate owns its fields: when the last strong owner drops, a generated destructor
releases every `shared` and `weak` field before the payload stops being reachable. A `unique`
aggregate releases its fields statically at the end of the scope, and copying a struct keeps one
reference per owning field, so the copy can release its own.

Ownership and storage are independent: `unique heap T`, `shared heap T` and `weak heap T` are the
three field kinds, for scalars, enums, structs and variants alike. A struct that owns a `unique`
field is itself move-only, so it can be built or moved but never copied
(`ZLANG3010: a struct with a unique field can only be built or moved, not copied`).

A fresh value can be built straight into a `shared` field:

```zlang
struct Child {
    int32 value;

    constructor(clone int32 value) {
        self.value = value;
    }
}

struct Holder {
    shared heap Child child;
}

function main(): clone int32 {
    stack Holder holder;
    holder.child = Child(1);
    return holder.child.value;
}
```

The block is allocated, the value is copied into it and the field keeps the only strong reference, so
the old payload is released as the field is overwritten. A `weak` field takes an existing strong
owner instead — building a fresh payload into a weak slot would drop it on the same statement
(`ZLANG1004: a weak field must be assigned from an existing strong owner`).

A variant can live on the heap too. Because a variant payload is a scalar or an enum, a variant
never owns memory, so a shared variant block needs no destructor:

```zlang
variant Shape = Circle(int32 radius)
              | Rect(int32 width, int32 height);

function read(clone Shape shape): clone int32 {
    return match (shape) {
        Circle(radius) => radius,
        Rect(width, height) => width + height
    };
}

function main(): clone int32 {
    shared heap Shape shape = Circle(3);
    weak heap Shape borrowed = shape;
    stack result_type<shared Shape, status_code> upgraded = borrowed.upgrade();
    stack int32 result = -1;
    if (upgraded.is_ok()) {
        shared heap Shape strong = upgraded.get();
        result = read(strong);
    }
    return result;
}
```

`match` reads a heap variant through its handle, so the tag and the payload are dereferenced for you.
A heap variant can be a field kind like any other aggregate, and the variant type may be declared
after the struct that holds it.

A bounded string can live on the heap too: the characters are the payload and the view is the
label, so the ownership kind decides when the buffer is freed.

```zlang
unique heap string[8] name = "hola";
shared heap string[8] other = "chao";
```

A `shared heap string[N]` initialized from another one shares the buffer and retains it; a
`unique heap string[N]` is move-only, so `move` transfers the buffer and clears the source. A heap
string needs an explicit capacity.

Arrays carry two axes: the container's storage and ownership, and the element's. Two heap arrays
with the same shape share one C type. `shared heap array[N] T` builds the block in place and shares
it: a second handle retains the block instead of copying it. When the container owns `heap` elements,
a generated block destructor releases them as the last strong holder drops, so the elements are not
released at each holder's scope end.

A `unique heap array[N] T` is built in place and cannot be copied; only a shared container is
shareable today.

## Upgrading a weak handle

`weak` never keeps the payload alive, so reading it directly is rejected
(`ZLANG3023: a weak handle can only be read through upgrade()`). `upgrade()` returns
`result_type<shared T, status_code>`: on success it adds one strong reference that the result owns,
and `get()` borrows it. Binding the borrowed handle to a `shared heap` declaration retains a second
reference, exactly like copying a `std::shared_ptr`. When the payload is already gone, `is_ok()` is
false and the status message explains why.

## Views

A view borrows a window over an array without copying it.

```zlang
function main(): clone int32 {
    stack array[8] int32 data = {1, 2, 3, 4};
    stack view<int32> window = to_view(data, 1U, 3U);
    return window[0];
}
```

A view cannot outlive the storage it borrows (`ZLANG3008`) and cannot cross into a spawned thread
(`ZLANG3016`).

## Releases

Each owner gets exactly one release on every path that leaves its scope. The compiler builds the
control-flow graph, plans the releases and rejects a path that would release twice (`ZLANG3015`) or
leak (`ZLANG3014`). Control flow that re-enters a heap lifetime is `ZLANG3011`, and a `shared` cycle
is `ZLANG3020`.

The plan is what `--certificate` records, so a certificate can be checked without running the
program. See [Heap lifecycle](/docs/compiler/heap-lifecycle) and
[Lifecycle certificates](/docs/compiler/certificates).
