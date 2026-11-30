---
title: Self-hosting
description: Staged definition of done for the Zlang-written bootstrap compiler.
navigation:
  title: Self-hosting
---

# Self-hosting

Self-hosting is isolated in `selfhost/`. The production compiler remains the reference until the
bootstrap compiler reaches a byte-identical fixed point.

## Stages

| Stage | Definition of done |
| --- | --- |
| SH0 | A `.zlang` compiler supports the bootstrap subset and emits C11 for it. Unsupported syntax is a stable diagnostic. |
| SH1 | Production `zlang` compiles the bootstrap sources to `selfhost/build/selfhost.c`, and the host C compiler builds `selfhost/bin/zlang_selfhost`. |
| SH2 | The bootstrap compiler compiles its own source to `stage1.c`; `stage1` compiles the same source to `stage2.c`; both C files are byte-identical. |
| SH2b | The bootstrap compiler accepts several source files and emits one C translation unit; the bootstrap itself is split across `src/*.zlang`. |
| SH3 | Stage 1 compiles the self-host conformance corpus and generated executables match golden output, including `file:line:column` diagnostics. |
| SH4 | A script under `scripts/` runs SH1–SH3 inside `verify_all.sh`. |

## Bootstrap subset

The subset is deliberately smaller than the current language: `stack` scalars, bounded strings,
fixed arrays, top-level functions, assignments, `if`, `while`, calls, literals and checked scalar
operators. A single native host bridge provides stdin/stdout byte I/O for the bootstrap; all compiler logic is
written in Zlang. Generics, concurrency, modules and heap are out of scope for SH0–SH4.

## Why staged

A compiler that compiles itself is a proof of language maturity, not a rewrite shortcut. Each stage
keeps a runnable artifact and a golden comparison. The production compiler is never replaced by an
unproven stage.

## See also

- [Compiler](/docs/compiler)
- [Architecture decisions](/docs/compiler/architecture-decisions)
