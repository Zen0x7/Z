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

## Fixed capacities

| Limit | Value |
| --- | --- |
| Modules in one assembly | 16 |
| Path length | 256 characters |
| Source text per module | 32768 bytes |
| Tokens per module | 1024 |
| Comments per module | 128 |
| Declarations per module | 64 |
| Aliases in a project | 16 |
| Native libraries in a project | 16 |
| Native paths per library | 16 |
| Assembled source | 32768 bytes |
| Driver source buffer | 65536 bytes |
| Driver emitted-C buffer | 262144 bytes |

These are compile-time capacities in the current driver, not language constants. Exceeding one is
a compiler failure. They will need to become dynamic or configurable before large multi-module
projects are practical.

## Known limits

- The configuration parser supports the documented line-oriented subset of YAML, not full YAML.
- Only module declarations named by imports are bound; arbitrary symbol re-export is not supported.
- There is no incremental build, cache, module ABI or separate compilation.
- Native bridge signatures are generated from bodiless functions in the assembled program; native
  implementation files are supplied by the project.
- Ownership and lifetime analysis stops at native bridges. Native memory must be managed by native
  code unless a bridge function exposes an explicit release operation.

See [Interoperability](/docs/specification/interoperability) for bridge generation.
