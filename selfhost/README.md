# Self-hosting worktree

This directory is isolated from the production compiler. The C core in `compiler/` is not replaced
by these files; `selfhost/` is a staged bootstrap target that must prove a fixed point before it is
promoted anywhere.

## Definition of done

### SH0 — bootstrap subset

A compiler written in `.zlang` under `selfhost/src/` supports exactly the subset needed to express
itself:

- `stack` scalars (`uint32`, `int32`, `boolean`) and bounded `string[N]`;
- fixed arrays of scalars and bounded strings;
- `struct` declarations with scalar fields: a capitalised type name is emitted as `struct Name`, a field
  line is translated by shape, and the closing brace is tracked by a flag so C gets `};`;
- multiple input files concatenated in dependency order, as SH2b specifies; calls to an imported
  function work because the definition is emitted before the caller;
- top-level functions with `clone`/`reference` scalar parameters and scalar returns;
- `if`, `while`, assignment, compound assignment, calls, literals and checked scalar operators;
- a single native host bridge for stdin/stdout byte I/O (`@native/hostio`);
- line comments;
- no generics, no concurrency, no modules and no heap.

The host bridge is a bootstrap adapter, not part of the compiler logic. All lexer, parser and emitter
logic stays in `selfhost/src/*.zlang`. Unsupported syntax is rejected by the production compiler
before bootstrap; stage 1 never silently emits C for constructs outside SH0.

### SH1 — bootstrap binary

The production `zlang` driver compiles `selfhost/src/*.zlang` into
`selfhost/build/selfhost.c`. The host C compiler builds `selfhost/bin/zlang_selfhost`.

### SH2 — fixed point

`zlang_selfhost` takes the module files in dependency order and writes C to standard output:

```sh
./bin/zlang_selfhost src/output.zlang src/lexer.zlang src/emit.zlang src/main.zlang > build/stage1.c
```

The emitted C is built as `zlang_stage1`. Stage 1 compiles the same sources into `stage2.c`; stage 2
builds `zlang_stage2`. `stage1.c` and `stage2.c` must be byte-identical. This point is verified by
`zlang.cli.selfhost` in CTest.

### SH3 — conformance

Stage 1 compiles `selfhost/tests/*.zlang`; native compilation and execution must match the
corresponding `selfhost/golden/*.expected` files. The corpus covers arithmetic, functions,
declarations, loops, arrays, strings and structs. `error_string.zlang` checks that a lexical error is
reported as `file:line:column: error[ZLANG1002]: ...` on stderr with a non-zero exit code, and
`unsupported_heap.zlang` checks that a construct outside the subset is refused with `ZLANG1004` instead
of copied into the output.

### SH2b — multiple translation-unit inputs

`zlang_selfhost` accepts several `.zlang` files and emits one C translation unit. The bootstrap is
split into `src/output.zlang`, `src/lexer.zlang`, `src/emit.zlang` and `src/main.zlang`, resolved by
the production compiler through `import { ... } from "./file";`. Module resolution and name
canonicalization stay in the production driver; the bootstrap only concatenates the files in
dependency order.

### SH4 — integration

`selfhost/` has its own `zlang.yaml`, embedded runtime under `build/include/zlang`, and a script
under `scripts/` used by `verify_all.sh`. A regression in the subset fails the normal gate.

### SH5 — the starter program

Still open, and honest about why: `starter/app/app.zlang` uses modules, a native bridge, heap
ownership, generics (`result_type<executor, status_code>`) and the whole `@stdlib/concurrent`
surface. Compiling it with the bootstrap needs the bootstrap to understand all of that, which is the
full language, not the bootstrap subset. What changed here is the precondition: the bootstrap now
refuses such a file loudly instead of emitting broken C silently.

## Non-goals for this stage

- Replacing `compiler/` with the self-hosted compiler.
- Supporting the full 0.50 language in the self-hosted compiler.
- Adding runtime reflection, dynamic growable containers or hidden state.
- Pushing anything without explicit authorization.
