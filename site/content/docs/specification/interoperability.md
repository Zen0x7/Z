---
title: Interoperability
description: Native bridge declarations, zlang.yaml modules and generated C signatures.
navigation:
  title: Interoperability
---

# Interoperability

Zlang does not mirror C headers, structs or symbols directly in YAML. The project declares the
Zlang-facing API in a `.zlang` bridge file; `zlang` generates C signatures and a bridge source;
native `.c` files implement those signatures. There is no `extern` or `bridge` keyword.

## Native bridge declaration

The native module declares its exports with bodiless functions:

```zlang
function my_add(clone int32 left, clone int32 right): clone int32;
```

The consumer imports the export with a quoted alias:

```zlang
import { my_add } from "@native/my_math";
```

`@app/...` is built in. `@foo/...` resolves through `modules.foo.base_path`. `@native/foo`
resolves through the Zlang source listed by `modules.foo.bridge.api` and activates that module's
bridge and build flags. The import parser accepts concurrent stdlib names such as `executor`,
`strand` and `make_strand` as imported identifiers.

## Project configuration

`zlang.yaml` is the single project configuration file. It is a deliberately small line-oriented
subset of YAML, not a general YAML implementation.

```yaml
compiler:
  max_specializations: 512
  c_output: "build/app.c"
  executable_output: "bin/app"
  bootstrap_header: "bootstrap/bootstrap.h"
  include_dirs:
    - "build/include"
    - "."
  sources:
    - "bootstrap/bootstrap.c"
  link_libraries:
    - "m"
  link_flags:
    - "-pthread"

modules:
  app:
    base_path: "./app"
  my_math:
    base_path: "./math"
    bridge:
      api: "bridge/api.zlang"
      header: "my_math.h"
      source: "my_math.c"
```

| Section | Field | Meaning |
| --- | --- | --- |
| `compiler` | `max_specializations` | ceiling for generated ownership and storage variants |
| `compiler` | `specialization_growth` | allow the variant table to grow when the ceiling is reached |
| `compiler` | `c_output` | generated C path, relative to project root |
| `compiler` | `executable_output` | executable path, relative to project root |
| `compiler` | `bootstrap_header` | header included before the runtime; defines allocator hooks |
| `compiler` | `include_dirs` | host compiler include paths |
| `compiler` | `sources` | host C sources compiled with generated C |
| `compiler` | `link_libraries` / `link_flags` | host linker inputs |
| `modules` | `base_path` | root for `@name/...` imports; defaults to `./<name>` |
| `bridge` | `api` | `.zlang` file with bodiless declarations, under `base_path` |
| `bridge` | `header` | generated header name, under `<base_path>/bridge/` |
| `bridge` | `source` | generated source name, under `<base_path>/bridge/` |

Paths resolve relative to the project root and must stay inside it. Repeated include dirs, sources,
libraries and link flags are emitted once. Only modules reached through a quoted alias contribute
flags to the host compiler.

## Generated files

For each used module with both `bridge.header` and `bridge.source`, `zlang` writes:

- a header with declarations for matching bodiless functions;
- a source file that includes that header and marks the implementation site.

The header is regenerated on every compile. The source is user-owned and is never overwritten.
Implement exported declarations in the configured native sources, not in `bridge.source`. The
generated header includes `<stdbool.h>`, `<stdint.h>` and, unless scaffolding is disabled,
`<zlang/runtime/runtime.h>`.

## Native ownership contract

Native calls use one C signature per exported function. `clone` passes a value copy; `reference`
passes a call-scoped borrow; `move` transfers ownership to the native side. `move` into a native call
uses an ownership-mask variant when one is generated.

The compiler cannot observe what native code does after the call. Native code must not retain a
`reference` argument beyond the call. A `move` argument becomes native-owned; the generated bridge
declares `zlang_<alias>_release(void *handle)` so native code can implement the corresponding cleanup
when needed. Native code owns its lifetime decisions after transfer. Retaining a borrowed pointer,
double-releasing a moved handle or ignoring the release callback is a native implementation error.

All registered stdlib functions return `result_type<T, status_code>`, including every function in
`@stdlib/concurrent`. Native payloads use the canonical result layout; no bridge function returns a
bare status or payload.

## Current limits

- The bridge generator supports `void`, boolean, integer, floating and bounded-string signatures.
  Arrays, views, structs, variants and generic applications are not bridge ABI types yet.
- `bridge.api` is recorded as a module source and loaded through native imports.
- No C header is parsed and no C struct is generated automatically; the YAML contains build
  facts only.
- The config parser accepts the flat structure above with two-space indentation. It does not
  support anchors, flow collections or arbitrary YAML expressions.

See [Modules and limits](/docs/compiler/modules) for assembly boundaries.
