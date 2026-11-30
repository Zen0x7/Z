# Zlang working specification notes

Current version: **0.50**

The normative specification is published at <https://z.iantorres.cl/docs/specification>. This file is
a compact working note for agents: it records the current contract and the decisions that produced
it. When it disagrees with the site, the site wins until this file is updated.

## Contract summary

Zlang is a source-to-source language. `zlang` emits C11 that calls the header-only `zlang_*` runtime;
a native C toolchain produces the executable. There is no VM, bytecode, runtime type metadata,
garbage collector or hidden heap allocator; heap lifetime is planned statically and released through replaceable hooks. Names, types, capacities and storage locations are
resolved by the compiler.

Generated C:

- includes `<stdint.h>`, `<stdbool.h>` and `<zlang/runtime/runtime.h>`;
- uses native C `if`, `while`, `for`, `break` and `continue`;
- never calls `malloc`, `calloc`, `realloc`, `free`, `strdup` or an equivalent service;
- never passes a callback to a runtime helper;
- preserves source order for observable `write` output;
- makes `--emit-c` output byte-for-byte identical to the C compiled by default.

## Types and values

| Zlang | Meaning | Emitted C |
| --- | --- | --- |
| `int32` | signed 32-bit | `int32_t` |
| `uint32` | unsigned 32-bit | `uint32_t` |
| `int64` | signed 64-bit | `int64_t` |
| `uint64` | unsigned 64-bit | `uint64_t` |
| `float` | IEEE-754 binary32 | `float` |
| `double` | IEEE-754 binary64 | `double` |
| `boolean` | `true` or `false` | `bool` |
| `string` | non-owning UTF-8 byte view | `zlang_string_t` |
| `arguments` | host argument view | `zlang_arguments_t` |
| `stream` | borrowed native stream handle | `zlang_stream_t` |
| `result_type<T, status_code>` | native result layout | `zlang_std_result_*_status_t` |
| `time()` | optional result capability | `uint64` nanoseconds |
| `dump()` | optional result capability | bounded canonical `string` view |

There is no implicit numeric conversion. Explicit conversions are `to_int32`, `to_uint32`,
`to_int64`, `to_uint64`, `to_float` and `to_double`. Arithmetic is checked for signed overflow;
signed minimum negation and zero-capacity failures trap. Floating arithmetic follows IEEE-754.

Strings are borrowed views. Variable concatenation requires `string[N]` storage and traps on
capacity overflow. Arrays have fixed capacity, bounds-checked index access, no logical length and
no append. Variable declarations state storage explicitly: `stack`, `static`, `static("name")`,
`thread_local` or `thread_local("name")`. Thread-local storage cannot combine with `static`,
`static("name")` or `heap`, and heap elements are prohibited inside it.

Structs, enums, interfaces, traits and `use` are compile-time constructs. A struct implements named
interfaces and uses traits. Inside a non-static method, `self` names the implicit receiver; fields are
also available without a receiver. Compound assignment accepts scalar identifiers, fields, `self.field`
and one-dimensional array elements with the same checked arithmetic as plain variables. Single
inheritance emits internal vtables and type tags; trait calls are direct calls. Scalar `heap` declarations allocate through the project replaceable acquire hook and release
through the matching hook on normal exit paths. Heap arrays, strings and aggregates are not
yet accepted.

## Generics

A declaration may list up to four type parameters; an application may pass up to four concrete type
arguments. Each application is monomorphized into a concrete C11 type or function. Generic structs
support flat instance methods; generic functions must be top-level and flat. Generic traits,
generic inheritance and variadic type packs remain out of scope.

## Native results and IO

Every registered standard library function returns `result_type<T, status_code>`. `T` is the
function's ideal value, `code` carries a `status_code`, and `what` is a bounded read-only message.
Functions with no recoverable failure return `SUCCESS`. Programmer and resource errors trap.

`result_type` is a stable envelope, not only an error wrapper. Optional capabilities are selected
at compile time. `time()` returns `uint64` elapsed nanoseconds; with `ZLANG_STD_RESULT_TIMING`
disabled it is the constant `0` and no clock read or timing state is emitted. `dump()` returns a
bounded canonical string containing `code`, `what`, the payload and elapsed time; with
`ZLANG_STD_RESULT_DUMP` disabled it returns the empty view. A user-defined `T` must implement
`dump(): string` before `result_type<T, status_code>.dump()` is valid.

Streams are borrowed, trivially copyable handles with a constant operations table. Stdio and
caller-owned memory streams implement the same contract as future sockets, pipes and devices.
Canonical IO forms are `read(source, destination, offset, count)` and
`write(destination, source, offset, count)`; convenience overloads keep implicit stdin/stdout.

Status constants are `STATUS_SUCCESS`, `STATUS_END_OF_INPUT`, `STATUS_IO_ERROR`,
`STATUS_INVALID_ARGUMENT` and `STATUS_CAPACITY`. C symbols and status enum constants remain
stable across the Zlang-facing lowercase type rename.

## 0.39 syntax and interfaces

Zlang 0.39 adds eight syntax forms: `label:` with `jump label;`, `switch`, value-producing
`match`, ternary `?:`, bitwise and shift operators, `do { ... } while (...)`, exclusive `uint32`
range literals `start..end`, and labeled `break`/`continue`.

It replaces field-only trait requirements with named interfaces:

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

Interfaces declare fields and method signatures. Traits declare required interfaces and provide
method bodies. Structs declare implemented interfaces and used traits. A struct satisfies an
interface only when all fields and signatures exist directly or through a used trait. A trait is
valid for a struct only when its required interfaces are implemented by that struct.

## Traps

`zlang_trap(code)` terminates without formatting, allocating or printing. Codes are:

| Code | Name |
| --- | --- |
| `1` | `ZLANG_TRAP_OVERFLOW` |
| `2` | `ZLANG_TRAP_BOUNDS` |
| `3` | `ZLANG_TRAP_CAPACITY` |
| `4` | `ZLANG_TRAP_INVALID_ARGUMENT` |
| `5` | `ZLANG_TRAP_DIVISION_BY_ZERO` |

## Diagnostics

Diagnostics use `file:line:column: error[ZLANGxxxx]: message`. Classes are `ZLANG1xxx` syntax,
`ZLANG2xxx` type, `ZLANG3xxx` resource. Stable codes cover unexpected tokens, unterminated strings,
invalid characters, unsupported constructs, literal range, duplicate or shadowed declarations,
duplicate switch cases and match patterns,
undefined identifiers, type mismatch, missing or excessive string capacity, initializer length and
unnecessary references. Resource errors point at the declaration that needs a limit. The compiler
may emit several diagnostics but emits no C when any error is present.

## Conformance

The maintained matrix lives in `tests/spec/test_cases.h`. It covers grammar productions, emission,
bounds, arithmetic, conversions, strings, arrays, functions, structs, traits, inheritance, generics,
native results, streams, diagnostics, golden examples and installed-package behavior.

## Decision history

- **0.30** — compile-time generics for structs and functions.
- **0.31** — native result layouts and structured registry metadata.
- **0.32** — IO returns byte-transfer results; explicit stream handles introduced.
- **0.33** — generic methods and result helper methods.
- **0.34** — scalar names and conversions become `int32`/`uint32`/`to_int32`/`to_uint32`.
- **0.35** — stable native stream contract with stdio and memory backends.
- **0.36** — built-in result names become `result_type<T, status_code>` and `status_code`.
- **0.37** — every registered stdlib function returns `result_type<T, status_code>`.
- **0.38** — opt-in result capabilities: `time()` and `dump()` selected by compile-time flags.
- **0.39** — labels, jumps, `switch`, `match`, ternary `?:`, bitwise and shift operators, `do while`,
  range literals, labeled loop jumps, and named interface contracts.
- **0.40** — `auto` type inference, generic interface constraints, bounded views and explicit C interop.
- **0.41** — tagged variants with destructuring `match`; `default` is required for non-variant
  selectors and optional for exhaustive variant matches.
- **0.42** — explicit `heap` storage, static lifetime planning, ownership-mask call variants,
  moved handle returns, owning heap fields and heap array blocks.

## 0.40 type inference and interop foundations

Zlang 0.40 adds local type inference with `auto`. A declaration with an initializer may replace its
type with `auto`; the compiler resolves the initializer type before memory planning and emission.
A native generic argument may also be `auto`, as in
`result_type<auto, status_code> value = query();`. The emitted C always uses the concrete type. A
declaration without an initializer cannot use `auto`.

Generic parameters may declare interface constraints with
`function describe<T implements { Named, Other }>(clone T value): string`. The compiler checks the
constraints when a generic application is specialized.

A bounded borrowed array window uses `view<T>` and `to_view(source, offset, count)`. `const view<T>`
is read-only and is the only view that can borrow a const array. The view is a
small descriptor with a borrowed data pointer and a runtime length. It can be passed by `clone` to a
function declaring a `view<T>` parameter. It cannot be stored in a struct or returned from a
function. Accesses are bounds-checked.

A bodiless function declaration is a native bridge export listed by `modules.<name>.bridge.api`:

```zlang
function abs(clone int32 value): int32;
```

The consumer imports it with `import { abs } from "@native/math";`. Zlang reads the configured
bridge source, generates `<base_path>/bridge/<header>` and `<base_path>/bridge/<source>`, and adds
`compiler` include dirs, sources, libraries and link flags for used aliases. The generated native
source is user-owned and is never overwritten. Paths must exist inside the module root, and repeated
flags are emitted once. Bridge declarations have no Zlang body, no variadics, no function pointers
and no implicit conversion to `status_code`.

## 0.41 tagged variants

A variant declaration names a closed set of constructors with flat payload fields:

```zlang
variant Shape = Circle(int32 radius)
              | Rect(int32 width, int32 height);
```

`Shape` is a compile-time tagged union. A constructor call such as `Circle(7)` produces a `Shape`
value. `match (value)` can destructure variants with binding patterns:

```zlang
return match (shape) {
    Circle(radius) => radius * radius,
    Rect(width, height) => width * height,
    default => 0
};
```

`match` remains a value expression; arms produce values and contain no `return`. Payload fields are
plain scalar or enum values. The C11 layout uses an internal tag and a union. No heap, vtable or
runtime type lookup is emitted. Duplicate constructors and duplicate match patterns are diagnostics.
A variant match is exhaustive when every constructor has an arm; missing constructors are
`ZLANG2007`, and `default` that hides an uncovered constructor is `ZLANG2008`.

Native structures are implemented in C and exposed through the generated bridge; Zlang source has
no C struct declarations.
`move` is valid only for a `: T` return (destination-passing) or between heap handles. Inline stack
bindings cannot be moved between each other: `stack T b = move a;` and `b = move a;` are
`ZLANG3010`. Copying inline bytes is `clone`; aliasing the stack slot prevents independent reuse of
the moved-from source. `ZLANG3007` remains reserved for future `heap -> static` downgrades.


Older numbered status sections and duplicated design notes were folded into the site specification
and removed from this working file.

## 0.42 heap and ownership

`heap` declarations allocate runtime-owned storage through the project replaceable hooks. A lifetime
phase records owners and release points. `heap T b = move a;` transfers a handle; `f(move x)` selects
a generated ownership-mask variant; returning a moved handle into a heap binding uses a
handle-return variant. Struct fields can own heap handles, heap arrays allocate one block with inline
elements, and releases are path-safe, scope-aware and null-safe after transfer.


## Native bridge

`zlang.yaml` has `compiler` and `modules` sections. `compiler` records `c_output`,
`executable_output`, `bootstrap_header`, `include_dirs`, `sources`, `link_libraries`, `link_flags`,
`max_specializations` and `specialization_growth`. `modules` records `base_path` and an optional
`bridge` with `api`, `header` and `source`. `@app/...` is built in; `@foo/...` resolves through
`modules.foo.base_path`; `@native/foo` resolves through `modules.foo.bridge.api`. Bodiless Zlang
functions are bridge exports. `zlang` generates C declarations into `<base_path>/bridge/<header>`
and a source scaffold into `<base_path>/bridge/<source>`; native `.c` files implement those
declarations.

## Concurrency and atomics

`thread_local` is explicit storage. `synchronized(mutex) { ... }` is the only lock construct. Atomic
scalars use `atomic_int32`, `atomic_uint32`, `atomic_int64` and `atomic_uint64`, with methods
`load(order)`, `store(value, order)`, `exchange(value, order)` and
`compare_exchange(expected, desired, order)`. Memory orders are `relaxed`, `consume`, `acquire`,
`release`, `acq_rel` and `seq_cst`. Generated C targets C11 atomics.

## Owning array slots

`array[N] heap T` gives each slot an owning heap handle. Outer storage may be `stack` or `heap`;
`static` and `thread_local` owning slots are rejected because they have no deterministic release
point. Nested ranks flatten indexes in row-major order and release slots before the array block.

## Locks and shared mutexes

`mutex` declares an exclusive C11 spin lock. `shared_mutex` declares a reader/writer lock.
`synchronized(m)` and `unique_lock(m)` take an exclusive lock; `shared_lock(m)` takes a shared
lock and requires `shared_mutex`. Each statement emits one matching unlock at block exit. `return`
and `jump` inside a lock block are rejected. Locks are not reentrant.

## Heap lifecycle observability

The lifecycle explorer is `zlang <source> --dump-lifetime=json`. It emits a stable JSON plan with
owners, releases, interprocedural summaries, specializations and CFG counts. The emitted C from
`--emit-c` remains the authoritative allocation and release order. Diagnostics `ZLANG3007`,
`ZLANG3010`, `ZLANG3011` and `ZLANG3014`–`ZLANG3023` report rejected ownership shapes.

## Analysis and module limits

Modules are resolved before lexing and assembled into one source and one AST. Canonical names keep
identifiers unique across modules; imported declarations are bound before emission. There is no
separate object file, module ABI, incremental cache or cross-module ownership domain. Current
fixed capacities are 64 modules, 64 aliases, 64 native libraries, 64 native paths per library,
256 KiB per module source, 4 MiB assembled source, 16384 tokens per module, 512 declarations per
module and 256-character aliases and names. Exceeding a capacity is a compiler failure.

Native bridge support covers scalar, boolean, floating and bounded-string signatures. Arrays,
views, structs, variants and generic applications do not cross the bridge ABI yet. The `zlang.yaml`
parser accepts the documented line-oriented subset, not arbitrary YAML.

## Threads

`thread` is the joinable handle. `stack result_type<thread, status_code> worker_result = spawn
task(payload); stack thread worker = worker_result.get(); join worker;` starts a declared function
on a new thread and joins it in the declaring function (`ZLANG3012`). Spawn arguments are owned
scalar values; references, arrays, views, strings and structs are unsupported (`ZLANG3013`). There
are no detached threads in this contract.

## 0.46 — Robust ownership

A CFG-based ownership pass tracks stable owner IDs, thread domains, transfers and releases.
Interprocedural summaries describe consumed, returned and borrowed owners. Every accepted program
has a planned release or transfer on every CFG exit. Unsupported ownership paths are diagnostics.
`--dump-lifetime=json` exposes owners, releases, summaries and CFG counts.

## 0.47 — Executors, strands and timers

`executor`, `strand` and `timer` are opaque stdlib handles. `post` enqueues a declared function on
an executor or strand. `after` schedules a one-shot task with an explicit millisecond delay. All
constructors and operations return `result_type<T, status_code>`; borrowed main-domain owners cannot
cross into executor, strand or spawned tasks without `move`. The generated C packs arguments into a
call-site context and releases it after completion.

## 0.50 verifiable output and self-hosting

Generated C can be accompanied by a lifecycle certificate: canonical JSON with a schema version, the
toolchain and language versions, a `zlang-rot64` digest of the assembled source and of the generated
C, every owner and release with a stable node id, per-specialization summaries and the analyzed CFG
edge list. `zlang_verify` recomputes both digests, validates the structure and re-derives
reachability, rejecting any plan whose releases let one path release the same owner twice. The
verifier is a separate binary and is fuzzed.

`selfhost/` holds a bootstrap compiler written in Zlang. It supports stack scalars, bounded strings,
fixed arrays, functions, `if`, `while`, assignment, calls, literals, scalar operators and a single
native host I/O bridge. `zlang_selfhost` reads several source files and emits one C translation
unit; stage 1 emits the same C as stage 2, so the compiler reaches a byte-identical fixed point and
a golden corpus covers behaviour and lexical diagnostics. The production compiler still owns the
full language.

`zlang check <source>` parses, type-checks and plans lifetime without emitting C.
`zlang explain ZLANGnnnn` prints the meaning and remedy for every stable code, and a mechanical
check keeps the catalog complete.
