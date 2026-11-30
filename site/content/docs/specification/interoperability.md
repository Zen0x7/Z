---
title: Interoperability
description: Native bridge declarations, zlang.yaml libraries and generated C signatures.
navigation:
  title: Interoperability
---

# Interoperability

Zlang does not mirror C headers, structs or symbols directly in YAML. The user declares the
Zlang-facing API in `.zlang`; `zlang` generates C signatures and a bridge source; native `.c` files
implement those signatures. There is no `extern` or `bridge` keyword in the language.

## Native bridge declaration

The library declares its exported API with bodiless functions in a configured `src` file:

```zlang
function my_add(clone int32 left, clone int32 right): clone int32;
```

The consumer imports the export with a quoted alias:

```zlang
import { my_add } from "@native/my_math";
```

`@app/...` is built in. `@foo/...` resolves through `libraries.foo.base_path`. `@native/foo`
resolves through the `src` entries of `libraries.foo` and activates that library's bridge and build
flags. `from` always takes a quoted string; function declarations do not have a `from` clause.

## Project configuration

`zlang.yaml` is the single project configuration file. It is a deliberately small line-oriented
subset of YAML, not a general YAML implementation.

```yaml
modules:
  my_math:
    base_path: "./math"
    bridge:
      header: "./native/my_math.h"
      output: "./native/my_math_bridge.c"
    bridge:
      api: "api.zlang"
      - api.zlang
    include_dirs:
      - "./native/my_math/include"
    sources:
      - "./native/my_math/api.c"
    modules:
      - "m"
    link_flags:
      - "-pthread"
```

| Field | Meaning |
| --- | --- |
| `base_path` | Root used by `@my_math/...` module imports. |
| `bridge.header` | Generated C header containing exported prototypes. |
| `bridge.output` | Generated bridge source. It includes the generated header. |
| `src` | Zlang source files belonging to the library. |
| `include_dirs` | Include flags added when the library is used. |
| `sources` | Native C files added when the library is used. |
| `libraries` | Linker libraries added when the library is used. |
| `link_flags` | Linker flags added when the library is used. |

Paths resolve relative to the project root and must stay inside it. Repeated include dirs, sources,
libraries and link flags are emitted once. Only libraries reached through a quoted alias contribute
flags to the host compiler.

## Generated files

For each used library with both `bridge.header` and `bridge.output`, `zlang` writes:

- a header with declarations for matching bodiless functions;
- a source file that includes that header and marks the implementation site.

Generated files are overwritten on every compile. Implement the exported declarations in the
configured native `sources`, not in `bridge.output`. The generated header includes `<stdbool.h>`,
`<stdint.h>` and `<zlang/runtime/runtime.h>` so the Zlang ABI types are available.

## Current limits

- The bridge generator supports `void`, boolean, integer, floating and bounded-string signatures.
  Arrays, views, structs, variants and generic applications are not bridge ABI types yet.
- `src` is recorded for library organization; module loading is still driven by imports in the
  assembled program.
- No C header is parsed and no C struct is generated. The YAML contains build facts only.
- Native calls use one C signature per exported function. `clone` passes a value copy; `reference`
  passes a borrowed pointer. `move` is not a native parameter mode and a moved call argument to a
  bridge function is rejected. Native code owns its lifetime decisions: retaining a borrowed
  pointer after the call is unsafe and is a native implementation error.
- No automatic release callback is generated for native-owned memory.
- The config parser accepts the flat structure above with two-space indentation. It does not
  support anchors, flow collections or arbitrary YAML expressions.

See [Modules and limits](/docs/compiler/modules) for assembly boundaries.

## Generated bridge declarations

A bridge library lists Zlang sources under `libraries.<name>.src`. Functions declared without a body
become one C prototype each. Data declarations needed to implement those prototypes are emitted in
the same generated header inside a `#ifndef ZLANG_BRIDGE_SCAFFOLDING_DISABLED` block. The generated
application C defines that macro before including the header, so the scaffolding exists only for
the native implementer.

```zlang
struct NativePoint {
    stack int32 x;
}

function make_point(clone int32 x): clone NativePoint;
```

The native source includes the generated header and implements `make_point`. `move` is accepted in
both directions under a no-retention contract: the native side must not keep ownership after the
call.
