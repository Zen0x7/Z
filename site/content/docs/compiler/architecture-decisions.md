---
title: Architecture decisions
description: Locked decisions for weak ownership, native release and specialization growth.
navigation:
  title: Architecture decisions
---

# Architecture decisions

These decisions are locked for the current language level. They refine the site specification; they
do not add a second source of truth.

## ADR-010 — weak ownership

`weak heap T` declares a non-owning handle. It never retains, never releases and does not contribute
to shared ownership cycles. A weak handle initialized from a shared owner is valid only while that
owner is live in the same function. A use after the owner scope or after its release is
`ZLANG3023`. Weak fields may break arbitrary `A -> B -> C -> A` shared graphs.

**Consequence:** weak handles are static borrows with a compiler-checked lifetime, not runtime
weak references and not a second ownership class.

## ADR-011 — native release callback

`move` into a native bridge transfers ownership. The generated bridge header declares
`zlang_<alias>_release(void *handle)` so native code can provide the matching cleanup. `reference`
remains a call-scoped borrow; native code must not retain it. The compiler cannot observe native
retention, so the contract is native implementation responsibility.

**Consequence:** no hidden native ownership tracking, no finalizer registry and no runtime callback
table are generated.

## ADR-012 — dynamic specialization growth

`compiler.max_specializations` bounds generated ownership and storage variants. With
`compiler.specialization_growth: true`, the table grows up to the configured implementation limit;
otherwise reaching the ceiling is `ZLANG3019`. The canonical specialization key is exposed in the
lifecycle JSON so each variant is reproducible.

**Consequence:** monomorphization remains compile-time and deterministic; growth never changes the
analysis contract.

## See also

- [Heap lifecycle](/docs/compiler/heap-lifecycle)
- [Lifecycle explorer](/docs/compiler/lifecycle-explorer)
- [Modules and limits](/docs/compiler/modules)
