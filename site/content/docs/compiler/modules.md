---
title: Modules and limits
description: How zlang resolves imports, assembles modules, configures builds and reads native bridges.
navigation:
  title: Modules and limits
---

# Modules and limits

`zlang` resolves imports before lexing the final program. Every reachable module is read into a
single assembled source, then compiled as one translation unit. There is no separate object file
per module and no module linker.

## Resolution

- `@std/<domain>` activates a registered standard-library function.
- `@stdlib/concurrent` activates the concurrent domain. Its names are stdlib exports, not language
  keywords.
- A relative specifier resolves from the importing file's directory.
- `@app/<path>` resolves from the project root.
- `@name/<path>` resolves from `modules.name.base_path`.
- `@native/name` resolves to the Zlang source listed by `modules.name.bridge.api` and activates that
  module's bridge and build flags.

Scanned module declarations (`function`, `struct`, `enum`) receive canonical names. Root module
names stay unchanged; other modules use `m_<module-id>_<name>`. Imported names are bound to these
canonical names before emission. A missing declaration, ambiguous binding, cyclic import or path
outside the project root is an error.

## Configuration

`zlang.yaml` has two top-level sections. `compiler:` records build facts:

```yaml
compiler:
  max_specializations: 512
  specialization_growth: true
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
```

`modules:` records logical modules and native bridges. There is no `libraries:` section and no
compatibility alias:

```yaml
modules:
  app:
    base_path: "./app"
  mathutil:
    base_path: "./mathutil"
    bridge:
      api: "bridge/api.zlang"
      header: "mathutil.h"
      source: "mathutil.c"
```

`bridge.api` is a `.zlang` file under `base_path`. `bridge.header` and `bridge.source` are file
names under `<base_path>/bridge/`. `bridge.source` is user-owned: `zlang` never overwrites it.
`base_path` defaults to `./<key>`.

Compiler include dirs and sources resolve from the project root. Repeated include dirs, sources,
libraries and flags are emitted once. Only modules reached through an import contribute host flags.

## Analysis boundary

The semantic, lifetime, planner and emitter passes see one flat AST. Module boundaries do not create
separate ownership domains, ABI boundaries or release rules. Static containers with the same name
and exact type are shared across the assembled program; shared-static nesting is checked across
imported call targets.

A module is not compiled until an import reaches it. Unreachable files are not loaded. Native
bridges contribute host flags only when a quoted alias is used.

## Current capacities

| Limit | Value |
| --- | --- |
| Modules in one assembly | 64 |
| Native modules | 64 |
| Paths per native module | 64 |
| Path length | 1024 characters |
| Source text per module | 256 KiB |
| Tokens per module | 16384 |
| Comments per module | 1024 |
| Declarations per module | 512 |
| Aliases in a project | 64 |
| Assembled source / driver source | 4 MiB |
| Driver emitted-C buffer | 16 MiB |
| Static lifetime owners | 512 |
| Lifetime release actions | 1024 |
| Ownership CFG nodes | 1024 |
| Ownership CFG edges | 4096 |

These are compile-time capacities in the current driver, not language constants.

## Known limits

- The configuration parser supports the documented line-oriented subset of YAML, not full YAML.
- Only module declarations named by imports are bound; arbitrary symbol re-export is not supported.
- There is no incremental build, cache, module ABI or separate compilation.
- Native bridge signatures are generated from bodiless functions in the assembled program; native
  implementation files are supplied by the project.
- Ownership and lifetime analysis stops at native bridges. Native memory must follow the no-retention
  contract or expose an explicit native release operation.
