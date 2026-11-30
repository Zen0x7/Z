---
title: Modules and limits
description: How zlang resolves imports, assembles modules and where the analysis boundary sits.
navigation:
  title: Modules and limits
---

# Modules and limits

`zlang` resolves imports before lexing the final program. Every reachable module is read into a
single assembled source, then compiled as one translation unit. There is no separate object file
per module and no module linker.

## Resolution

- `@std/<domain>` activates a registered standard-library function. It is not a source module.
- A relative specifier resolves from the importing file's directory.
- `@app/<path>` resolves from the project root.
- `@name/<path>` resolves from `libraries.name.base_path` in `zlang.yaml`.
- `@native/name` in a `from` clause resolves to `libraries.name.bridge.header`.

Scanned module declarations (`function`, `struct`, `enum`) receive canonical names. Root module
names stay unchanged; other modules use `m_<module-id>_<name>`. Imported names are bound to these
canonical names before emission. A missing declaration, ambiguous binding, cyclic import or path
outside the project root is an error.

## Analysis boundary

The semantic, lifetime, planner and emitter passes see one flat AST. That gives them whole-program
visibility inside the compiled entry point, including imported declarations. It also means:

- module boundaries do not create separate ownership domains;
- an imported heap function follows the same lifetime rules as a local function;
- static containers with the same name and exact type are shared across the assembled program;
- the shared-static nesting warning looks across all imported call targets;
- generated C names are unique across the assembled program, not per module.

A module is not compiled until an import reaches it. Unreachable files are not loaded. Native
libraries contribute host flags only when a quoted alias is used.

## Current capacities

| Limit | Value |
| --- | --- |
| Modules in one assembly | 64 |
| Path length | 1024 characters |
| Source text per module | 256 KiB |
| Tokens per module | 16384 |
| Comments per module | 1024 |
| Declarations per module | 512 |
| Aliases in a project | 64 |
| Native libraries in a project | 64 |
| Native paths per library | 64 |
| Assembled source / driver source | 4 MiB |
| Driver emitted-C buffer | 16 MiB |
| Static lifetime owners | 512 |
| Lifetime release actions | 1024 |

These are compile-time capacities in the current driver, not language constants.

## Known limits

- The configuration parser supports the documented line-oriented subset of YAML, not full YAML.
- Only module declarations named by imports are bound; arbitrary symbol re-export is not supported.
- There is no incremental build, cache, module ABI or separate compilation.
- Native bridge signatures are generated from bodiless functions in the assembled program; native
  implementation files are supplied by the project.
- Ownership and lifetime analysis stops at native bridges. Native memory must be managed by native
  code unless a bridge function exposes an explicit release operation.

See [Interoperability](/docs/specification/interoperability) for bridge generation.

Modules are logical only. `zlang` resolves imports, folds reachable sources into one assembled
translation unit and emits one C file that includes the runtime header. There are no module object
files, no module ABI and no module ownership domains. Any boundary described in these pages is a
source organization boundary, not a runtime boundary.
