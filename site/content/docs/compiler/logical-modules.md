---
title: Logical modules
description: Why modules are source organization only and produce one C translation unit.
navigation:
  title: Logical modules
---

# Logical modules

Zlang modules are files that organize logic. The compiler resolves imports, canonicalizes names,
reads reachable module sources and drains them into one assembled source. The emitter then writes a
single C11 file with the runtime header. There is no object file per module, no module linker and no
separate ABI. Ownership and thread domains are properties of values, not of module boundaries.

Use modules to group declarations and imports. Do not use them to isolate state at runtime; use
`stack`, `static`, `heap`, `thread_local` and explicit locks for that.
