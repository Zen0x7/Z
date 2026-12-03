# Zlang roadmap

Current version: **0.51**

This file is a compact record of delivered language levels, locked decisions and remaining work. The
published specification at <https://z.iantorres.cl/docs/specification> is normative. Detailed design
history for old releases was folded into this summary and the site pages.

## Guiding rule

A Zlang program is a set of compile-time decisions that produces ordinary C11. Nothing is decided
at runtime that could have been decided at compile time.

## Locked decisions

- Source-to-source compilation to C11; no VM, bytecode, runtime type metadata or garbage collector.
- Header-only `zlang_*` runtime; generated C never allocates on the heap.
- Fixed-shape arrays with compile-time storage and bounds-checked access.
- Native C control flow; no callbacks or hidden runtime dispatch except internal vtables for
  single inheritance.
- Explicit `clone`, `reference` and `reference const ` parameter modes.
- Canonical `@std/<domain>` imports and domain-based activation macros.
- Stable diagnostic codes with one-based source locations.
- Compile-time generics with monomorphization; no runtime generic representation.
- Native `result_type<T, status_code>` layouts shared by the compiler registry and public headers.
- Result capabilities are compile-time flags; disabled capabilities have no runtime work.
- Borrowed native streams with one operations table for stdio, memory and future backends.
- Every registered stdlib function returns `result_type<T, status_code>`.

## Delivered scope

| Version | Delivered feature |
| --- | --- |
| 0.1–0.5 | C99 baseline, arrays, loops, functions, bounds checks, readable emitted C |
| 0.6–0.13 | Structs, enums, user types, comments, symbol roles, reserved namespace, parameter modes |
| 0.14–0.21 | Fixed arrays, inference, typed helpers, nested initializers, TTO, zero-argument and forward calls |
| 0.22–0.24 | Wide numeric primitives, conversions, deterministic random, stdlib imports, `write` replaces `print` |
| 0.25–0.29 | Bounded input, content strings, exact operand types, stdlib math/strings, inheritance and traits |
| 0.30 | Compile-time generics on structs and functions |
| 0.31 | Native result layouts and structured stdlib registry metadata |
| 0.32 | IO byte-transfer results and explicit stream handles |
| 0.33 | Generic struct methods and native result helper methods |
| 0.34 | Scalar rename to `int32`/`uint32` and `to_int32`/`to_uint32`; no aliases |
| 0.35 | Stable native stream contract with stdio and memory backends |
| 0.36 | Built-in result rename to `result_type<T, status_code>` and `status_code` |
| 0.37 | Uniform `result_type<T, status_code>` contract across all registered stdlib domains |
| 0.38 | Compile-time result capabilities: `time()` and `dump()` |
| 0.39 | Eight syntax forms and named interface/trait/struct contracts |

## Current shape

The standard library covers `io`, `math`, `program_options`, `random` and `strings`. Each registered
function records its result type, parameter modes and activation macro. Native result layouts live
in `<zlang/standard/result/result.h>`; status codes live in
`<zlang/standard/status/status.h>`; streams live in `<zlang/standard/io/stream.h>`.

Registry entries, public headers, emitted C, conformance tests, golden examples and site pages must
agree. Native parity is checked by matching compiler registry entries, header declarations and
documentation.

Traps remain traps. Null storage, invalid offsets, zero capacity and capacity overflow are
programmer or resource errors; a trapped function does not return a result. Recoverable outcomes
are reported through `status_code`.

## Browser toolchain

## Implemented 0.39 contract

Zlang 0.39 accepts labeled jumps, `switch`, value-producing `match`, ternary `?:`, bitwise and
shift operators, `do while`, exclusive `uint32` range literals and labeled loop jumps. Interfaces
are named field-and-method contracts. Traits require interfaces and provide method bodies. Structs
implement interfaces and use traits.

The playground builds Zlang entirely in the browser:

```text
.zlang source → zc.wasm → C → clang.wasm → object → lld.wasm → .wasm → WASI host
```

Build scripts in `tools/wasm/` produce artifacts from pinned upstream LLVM, Emscripten and wasi-sdk
sources. Artifacts are static files under `site/public/compiler/`, with notices in
`site/THIRD_PARTY_NOTICES.md`. No source or binary is sent to a server.

## 0.39 — syntax and interface contracts

Zlang 0.39 adds eight syntax features and replaces field-only trait requirements with named
interfaces.

| # | Feature | Syntax |
| --- | --- | --- |
| 1 | jump and labels | `label:` and `jump label;` — delivered |
| 2 | switch | `switch (value) { case literal: ... default: ... }` — delivered |
| 3 | match | `match (value) { literal => expression, default => expression }` — delivered |
| 4 | ternary | `condition ? then_expression : else_expression` — delivered |
| 5 | bitwise and shifts | `&`, `|`, `^`, `~`, `<<`, `>>` — delivered |
| 6 | do-while | `do { ... } while (condition);` — delivered |
| 7 | range literal | `start..end` for exclusive `uint32` ranges — delivered |
| 8 | labeled loop jumps | `outer: while (...) { break outer; continue outer; }` — delivered |

Interfaces replace ad-hoc trait field requirements:

```zlang
interface MyInterface {
    int32 value;
    function foo(): int32;
}

trait MyTrait requires MyInterface {
    function foo(): int32 {
        return self.value;
    }
}

struct MyStruct implements MyInterface {
    use MyTrait;
}
```

An interface is a named contract with fields and method signatures. A trait requires one or more
interfaces and supplies method bodies. A struct implements interfaces and uses traits. The compiler
checks that every implemented interface field and method exists on the struct, directly or through
a used trait, and that every trait requirement is satisfied by an implemented interface.

## 0.40 type inference and interop foundations

- `auto` local declarations and `auto` native generic arguments — delivered.
- Generic interface constraints with `T implements { Interface, ... }` — delivered.
- `view<T>` with `to_view(source, offset, count)` — delivered.
- Duplicate `switch` cases, duplicate `match` patterns, function-scoped jump labels — delivered.
- `extern function` with explicit modes, a header, quoted local includes and `zlang.yaml native`
  include dirs, sources, libraries, link flags, path validation and flag deduplication — delivered.

## 0.41 tagged variants

- Variant declarations with named constructors and flat scalar or enum payloads — planned.
- Constructor calls that produce a variant value — planned.
- Destructuring `match` patterns with optional `default` for exhaustive variants — delivered.
- `extern struct` with header or `@native` alias — delivered.
- C11 tag + union layout with no heap, vtable or runtime lookup — planned.

## Remaining work

Historical follow-ups after 0.39:

1. ~~**User payload dumps.** Extend `dump()` to user-defined `T` only when `T` implements
   `function dump(): string`. Native payloads keep their current bounded canonical representation.~~
   Delivered.
2. ~~**Site specification sync.** Bring `grammar`, `statements`, `types`, `operations` and generated-C
   pages fully in line with 0.39 syntax, interfaces and result capabilities.~~ Delivered.
3. ~~**0.39 hardening.** Validate switch case types against the selector, finish match arm rules,
   check jump/label scope, and verify that labeled break/continue target an enclosing loop.~~ Delivered.
4. **Publish the local history.** Push only when the user authorizes it.

Standing constraints:

- Add new IO domains only through the existing native `stream` contract.
- Keep generic traits, generic inheritance and variadic type packs out of scope until explicitly
  locked.
- Keep the site specification synchronized with compiler, runtime and stdlib changes. `SPEC.md` and
  this file are working notes, not alternate sources of truth.

## Non-goals

- Runtime reflection or runtime names by string.
- Heap-backed strings, vectors, objects or growable storage.
- C++, Objective-C, threads, atomics, complex arithmetic and variable-length arrays.
- Callback-based iteration and runtime callbacks passed into helpers.
- Compatibility aliases for breaking renames.

Older design notes, duplicated completion sections and the historical pending checklist were
removed after their decisions landed or were superseded by the site specification.

## 0.42 heap and ownership

- `heap` scalar and array storage with replaceable `ZLANG_ALLOCATE`/`ZLANG_RELEASE` hooks.
- Static lifetime phase after semantics; cleanup is planned, not guessed by the emitter.
- `move` lifetime transfer: local heap handles, call sites, and returns into heap bindings.
- Ownership-mask specializations with distinct C bodies for moved parameters.
- Owning struct fields and heap array blocks with recursive/block cleanup.
- Path-safe release ordering, moved-source nulling and heap control-flow diagnostics.
- Golden example `examples/features/heap`.


## 0.43 bridge, concurrency and owning slots

- Native bridge configuration under `modules.<name>.bridge`; no `extern` or `bridge` keyword. — delivered.
- `thread_local` storage replaces `concurrent`; heap in thread-local storage is rejected. — delivered.
- C11 baseline with `atomic_int32`, `atomic_uint32`, `atomic_int64`, `atomic_uint64`,
  explicit memory orders and `synchronized(mutex)`. — delivered.
- Nested ranks for owning array slots with row-major flattening and recursive release. — delivered.

## 0.44 shared locks and documentation boundaries

- `shared_mutex` with `unique_lock` and `shared_lock` — delivered.
- Fixed declarations, interoperability, project scaffolding, heap lifecycle and module-limit
  documentation — delivered.
- Known analysis boundary: one assembled AST, fixed capacities, scalar bridge ABI and no
  interactive heap lifecycle explorer.

## 0.45 native import model and threads

- Native APIs are imported with `import { name } from "@native/alias";`; bodiless declarations live
  in library `src` files and generate one bridge signature per export. — delivered.
- `spawn` and explicit `join` with generated thread contexts. Unjoined handles are rejected. —
  delivered.
- `--dump-lifetime` prints the static lifetime plan. — delivered.
- Fixed capacities raised for medium projects. — delivered.

## 0.46–0.47 robustness and scheduling

- CFG ownership analysis, stable owner IDs, interprocedural summaries and lifetime JSON. — delivered.
- Storage-shape specialization bodies derived from call sites. — delivered.
- Explicit `spawn`/`join`, `executor`, `strand`, `post`, `after` and timer handles. — delivered.
- Concurrency names imported from `@stdlib/concurrent`; every registered stdlib function returns
  `result_type<T, status_code>`. — delivered.

## 0.48–0.49 product and formal closure

- `unique`, `shared` and `weak` heap ownership; recursive functions; native move callbacks. — delivered.
- `modules:` and `compiler:` configuration; no `libraries:` compatibility alias. — delivered.
- Starter with `app/`, `mathutil/bridge/`, `bootstrap/`, generated `build/` and `bin/`, plus CMake
  IDE support. — delivered.
- `install.sh`, versioned release bundle and GitHub release assets. — delivered.
- Negative corpus with stable code, message, line and column. — delivered.
- Weak dangling, arbitrary shared cycles, executor/strand domains, CFG lock graph and dominating
  common release points. — delivered.
- Formal lifecycle JSON schema and architecture decisions. — delivered.

## 0.51 signatures say what the compiler used to infer

Breaking: an array signature states its shape (`array[2][3] int32`), `array<T>` is rejected, and a
parameter writes its binding mode first (`clone const stack int32`). Additive: `clone unique heap T`
(requires `move`) and `clone shared heap T` (retains at the call site) put ownership in the signature,
which removes the call-site-specialized variants; `--emit-ast` dumps the parsed program; the stack
limit becomes a contract on the signature; a literal index past a declared extent is a compile-time
diagnostic. `clone weak heap T` is refused until the parameter type can carry `upgrade()`.

## 0.50 verifiable output and self-hosting

- Lifecycle certificates: canonical JSON bound to the source and generated C by hashes, with the
  full ownership plan and the analyzed CFG. `zlang_verify` re-derives reachability and rejects a
  plan that releases one owner twice on a single path. — delivered.
- Certificate fuzzing: `fuzz/certificate_fuzz.c` mutates certificates without a crash. — delivered.
- Self-hosting bootstrap in `selfhost/`: `src/output.zlang`, `src/lexer.zlang`, `src/emit.zlang` and
  `src/main.zlang` compile through the production driver, reach a byte-identical stage1/stage2 fixed
  point and pass a golden corpus. — delivered for the bootstrap subset.
- Self-host diagnostics: lexical errors are reported as
  `file:line:column: error[ZLANG1002]: ...` on stderr with a non-zero exit code. — delivered.
- `zlang check <source>` runs the front end and lifetime plan without emitting C. — delivered.
- `zlang explain ZLANGnnnn` documents every stable code; a check enforces full coverage. — delivered.
- `@std/strings` gains `parse_int32` and `format_int32`, so Zlang can convert between text and
  integers without a native bridge. — delivered.
- Interprocedural lock order: a call inside a lock region that acquires a lower-order mutex is
  rejected even when the acquisition lives in another function. — delivered.
- Release packaging ships the `zlang::zlang` CMake package, so `find_package(zlang CONFIG)` works
  from an installed bundle. — delivered.
- The wasm build compiles the full compiler core; `zlang.cli.wasm_sources` keeps the source list in
  sync. — delivered.
- GitHub Actions runs the complete `verify_all.sh` gate. — delivered.
- `zlang check` runs the emitter too, so it accepts exactly what `--emit-c` accepts. — delivered.
- A failed compilation never exits silently: the driver reports `ZLANG1000` when no diagnostic was
  produced. — delivered.

## 0.50 hardening: conformance corpus

No language surface changed; the release is the gate that keeps 0.50 honest.

- `tests/corpus/cases.txt` records every example, negative fixture, self-host source, standalone
  driver fixture, project and documented `zlang` block with its observed outcome. — delivered.
- One CTest case per entry; a `ZLANG1000` diagnostic always fails the case. — delivered.
- Determinism: two emissions of the same source are byte-identical. — delivered.
- Emitted-C check: every accepted unit builds with `-std=c11 -Wall -Wextra -Werror`. — delivered.
- Certificates: every accepted unit verifies, and a tampered copy is rejected. — delivered.
- Differential check: the native driver and `zc.wasm` emit identical C for 155 entries; the
  concurrent-import divergence is listed and counted. — delivered.
- `zlang check` and `--emit-c` agree on every entry: 256 programs accepted or rejected alike. —
  delivered.
- Documentation examples are compiled by `zlang.cli.doc_examples` before the corpus runs. — delivered.
