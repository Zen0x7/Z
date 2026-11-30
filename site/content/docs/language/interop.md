---
title: Native interop
description: Call C libraries through a bridge declaration.
navigation:
  title: Native interop
---

# Native interop

Zlang source does not declare C structs or C functions inline. A module declares a bridge, and the
import names the alias.

## The bridge

`zlang.yaml` gives a module a bridge, with the Zlang API and the C files behind it:

```yaml
modules:
  mathutil:
    base_path: "./mathutil"
    bridge:
      api: "bridge/api.zlang"
      header: "mathutil.h"
      source: "mathutil.c"
```

`bridge/api.zlang` lists the native functions with their modes:

```zlang
function add(clone int32 left, clone int32 right): int32;
function describe(reference string name): reference string;
```

Code imports them through the alias:

```zlang
import { add } from "@native/mathutil";
```

`zlang` generates `mathutil.h` next to `mathutil.c` and includes it before the runtime. A user-owned
`bridge/mathutil.c` is never overwritten.

## Modes mean ownership

| Mode | Meaning |
| --- | --- |
| `clone` | the callee receives a copy |
| `reference` | a borrowed pointer whose storage outlives the call |
| `move` | ownership passes to the native side |

For a `move` parameter the generated header also declares `zlang_<alias>_release(void *handle)`, so a
native library can free what it received. Transferring a handle that the native side is not allowed
to own is `ZLANG3017`.

## What stays out of the language

There is no `extern` keyword, no `bridge` keyword and no inline C. The bridge is configuration plus a
Zlang API file, which keeps one C translation unit as the only output. See
[Interoperability](/docs/specification/interoperability) for the normative rules.
