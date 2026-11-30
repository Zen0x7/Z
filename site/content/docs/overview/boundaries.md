---
title: Boundaries
description: What Zlang includes and what it leaves out.
---

# Boundaries

Zlang has a narrow scope.

## Included

- fixed-size arrays and bounded strings;
- checked arithmetic;
- structs and enums, with single inheritance;
- interfaces, traits and dynamic dispatch through a vtable;
- generics for structs and functions, with interface constraints;
- tagged variants with exhaustive `match`;
- functions with `clone` and `reference` parameters and `clone`/`reference`/value results;
- explicit storage: `stack`, `static`, `static("name")`, `heap` and `thread_local`;
- heap ownership kinds `unique`, `shared` and `weak`, released through a static plan;
- `view<T>`, `auto`, `thread`, `mutex`, `shared_mutex` and atomic scalars;
- execution handles `executor`, `strand`, `timer` and `work_guard` from `@stdlib/concurrent`;
- native loops and labeled `break`/`continue`;
- explicit `main`;
- domain-based standard library imports;
- native C libraries through `bridge` declarations;
- C11 output, lifecycle certificates and `zlang verify`.

## Not included

- virtual machine or bytecode;
- garbage collector;
- hidden heap allocation: every heap object is declared `heap` in source;
- runtime name lookup or reflection;
- dynamic array growth;
- multiple inheritance;
- exceptions;
- `async`/`await` syntax: concurrency is `spawn`/`join` and posting to handles;
- variadic generics and type packs;
- a formatter, language server or debug adapter.

These are non-goals, not missing features waiting to be documented.

## Work in progress

Language work that is not stable is not part of this reference. A feature appears here only when the
compiler implements it and golden examples cover it.
