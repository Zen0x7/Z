---
title: Compiler
description: How zlang plans storage and writes C.
navigation:
  title: Compiler
---

# Compiler

`zlang` writes C from Zlang source. By default it also calls a C compiler. With `--emit-c`, it stops after writing the `.c` file.

The compiler is a set of small stages. Each stage uses buffers owned by its caller. The core keeps no mutable globals and calls no allocator.

## Pages at this level

- [Overview](/docs/compiler) — this page.
- [Pipeline](/docs/compiler/pipeline)
- [Memory plan](/docs/compiler/memory-plan)
- [Heap lifecycle](/docs/compiler/heap-lifecycle)
- [Modules and limits](/docs/compiler/modules)
- [Emitted C](/docs/compiler/emitted-c)
- [Diagnostics](/docs/compiler/diagnostics)
- [Architecture decisions](/docs/compiler/architecture-decisions)
- [Self-hosting](/docs/compiler/self-hosting)
- [Lifecycle certificates](/docs/compiler/certificates)
- [Self-hosting](/docs/compiler/self-hosting)
