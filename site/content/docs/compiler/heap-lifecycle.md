---
title: Heap lifecycle
description: How Zlang plans ownership, moves and release points before emitting C.
navigation:
  title: Heap lifecycle
---

# Heap lifecycle

The heap lifecycle can be inspected with `zlang <source> --dump-lifetime`. The output lists each
owner, its scope, transfer state, ownership mask and every planned release. The emitted C from
`--emit-c` remains the authoritative trace of allocation, transfer and release order. There is no
interactive graphical explorer.

## Phases

1. **Syntax and semantics.** A heap declaration is valid only inside a function. The source type,
   storage qualifier and move markers are resolved.
2. **Lifetime plan.** A separate pass records allocation, ownership transfer and release events.
   Moved-from sources are nulled so a release never follows a transferred handle twice.
3. **Storage plan.** The planner computes fixed byte sizes. Heap objects do not consume the stack
   budget; only the handle does.
4. **Emission.** The emitter writes `zlang_heap_allocate`, `zlang_heap_release` and slot accesses.
   The project controls the allocator through `ZLANG_ALLOCATE` and `ZLANG_RELEASE`.

## Worked example

```zlang
function transfer(clone int32 value): int32 {
    return move value;
}

function main(): clone int32 {
    unique heap int32 seed = 7;
    unique heap int32 moved = transfer(move seed);
    stack int32 copy = moved;
    return copy;
}
```

`return move value` gives the function a value result: the caller supplies the destination. The
caller must pass a moved heap handle, so `transfer(move seed)` transfers ownership of `seed` into
`moved`. A value result with neither a moved argument nor a heap destination is `ZLANG3010`, because
the compiler cannot prove who releases the returned handle.

The generated C follows a fixed order:

```c
int32_t *app_local_seed = zlang_heap_allocate(sizeof(int32_t));
(*app_local_seed) = 7;
int32_t *app_local_moved;
app_fn_transfer_m1_h(app_local_seed, &app_local_moved);
int32_t app_local_copy = (*app_local_moved);
zlang_heap_release(app_local_moved);
zlang_heap_release(app_local_seed);
```

Exact names and whitespace may differ. The order does not: allocate, transfer, read, release. A
release for a return expression is emitted before the C `return`.

## Owning slots

```zlang
function main(): clone int32 {
    stack array[2][3] unique heap int32 slots;
    slots[1][2] = 7;
    return slots[1][2];
}
```

Each live slot owns one allocation. Nested ranks use row-major flattening: `[1][2]` maps to slot
`5` for extents `[2][3]`. Cleanup skips null slots, releases every live slot, then releases the heap
array block when the outer storage is `heap`.

## Diagnostics and rejected shapes

| Code | Meaning |
| --- | --- |
| `ZLANG3007` | move would require a copy |
| `ZLANG3010` | illegal or repeated move |
| `ZLANG3011` | control flow re-enters a heap lifetime |

The compiler rejects `static`/`thread_local` owning array slots, heap elements in thread-local
storage, heap declarations at file scope and cross-thread borrows. `shared heap` uses an atomic
control block and `weak heap` is a non-owning, compiler-checked borrow. There is no garbage
collector and no runtime ownership table.

## Nested aggregates and generated helpers

An aggregate that holds another owning aggregate by value participates in the same accounting: a copy
of the outer value retains through the inner clone helper, and the outer destructor calls the inner
destructor. A by-value cycle has no C representation and is `ZLANG3024`; a handle field breaks the
cycle.

Clone and destroy helpers are emitted only when a call site needs them. The collecting pass records
the requests, propagation reaches a fixed point over by-value fields, and the requested helpers are
declared before any body because a helper may call one whose type is defined later. A struct that is
only ever used on the stack therefore adds no helper code to the output.

## See also

- [Memory plan](/docs/compiler/memory-plan)
- [Declarations and storage](/docs/specification/declarations)
- [Functions and result categories](/docs/specification/functions)

## Shared owners

`shared heap` allocates an atomic control block before the payload. Each scope exit that still owns
the handle decrements the count; the last decrement frees the block. Cross-thread sharing is allowed
because the counter uses atomic operations. Cycles are rejected conservatively and require a manual
`weak` design in a later version.

## Formal ownership proof

The ownership pass now computes the control-flow graph of each function variant, propagates owner
state to a fixed point, computes post-dominators, and records every release with a stable owner ID,
value ID and CFG block ID. The lifecycle explorer reports these facts through
`--dump-lifetime=json`.

Summaries are computed per specialization and propagated transitively through the call graph. A
function that calls itself must be annotated with `recursive`; otherwise `ZLANG3022` is emitted.
Shared owners use an atomic control block: copying a shared handle emits `zlang_shared_retain` and
each release decrements the count. Shared ownership cycles of any length are rejected with
`ZLANG3020`; a `weak heap` field breaks an otherwise cyclic shared graph without retaining.
Using a weak handle after its source owner dies is `ZLANG3023`.

The CFG pass is the sole author of release actions. It places a release at each reachable exit,
at nested scope ends, or at a common dominating statement when that statement dominates every exit
and no later use of the owner remains. A dominating release suppresses the leak check on the exits
it dominates. The emitter only reads that plan. Release actions carry stable block and value IDs so
the lifecycle explorer can reproduce the proof.

Cross-thread borrows are rejected in the ownership pass. A heap owner in the `main` domain cannot be
passed into a spawned, executor, strand or timer function without `move`; doing so emits `ZLANG3016`.
Lock order is validated on the same CFG: any reachable acquisition of a lower-order mutex is
`ZLANG3018`, so sequential and branch-dependent inversions are rejected as well as nested ones.
Each function also gets a transitive minimum lock order, so calling a function that locks a
lower-order mutex inside a lock region is rejected as well.

A `shared heap` aggregate carries a generated destructor (`app_destroy_<type>`) into its control
block. It runs once, when the last strong owner drops, and releases every `shared` and `weak` field;
`unique heap` aggregates release their fields statically instead.

A struct with more than one owning field keeps one owner entry per field: the first release inside
`pair` is `strong_` and the second is `weak_link_` in declaration order.

`weak heap` declares a `std::weak_ptr`-style handle: it counts against the control block, never
retains the payload and never releases it, and does not contribute to shared cycles, so it can break
`A -> B -> A` ownership graphs. The plan records a weak owner and the emitter releases its weak count,
which is why `zlang_shared_weak_release` appears in the certificate. Native ownership transfer uses a
generated `<native>_release(void *handle)` callback: `move` gives ownership to the native side and
`reference` remains a call-scoped borrow.

The ownership solver lives behind the public `zlang/compiler/cfg.h` API. It provides CFG
construction, reachability, dominators, post-dominators and bitset algebra so dataflow properties
can be tested independently from Zlang programs. See
[Architecture decisions](/docs/compiler/architecture-decisions) for weak, native release and
dynamic growth decisions.
