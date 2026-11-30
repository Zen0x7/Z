---
title: Conformance corpus
description: How the repository proves that the compiler, the docs and the browser build agree.
navigation:
  title: Conformance corpus
---

# Conformance corpus

`tests/corpus/` is the stability gate. It records what the compiler does today for every fixture in
the repository and checks four properties that no single unit test can see.

## The manifest

`tests/corpus/cases.txt` has one line per entry:

```text
<target>|<expectation>
```

Targets are a repository path, `docs:<page>:<block-index>` for a fenced `zlang` block, or
`project:<dir>` for a directory with its own `zlang.yaml`. Expectations are:

| Expectation | Meaning |
| --- | --- |
| `ok` | the driver exits 0 and writes C |
| `library` | the driver exits 0 and reports a library translation unit |
| `diag:<code>` | the driver exits non-zero and reports that code |

The manifest is a baseline, not a wish list. A change that flips an entry is a deliberate language
decision and the diff shows it. Regenerate it after such a decision:

```sh
python3 tests/corpus/generate_cases.py
```

The generator compiles every candidate, so the manifest cannot claim behavior the compiler does not
have.

## Per-entry checks

Each entry is one CTest case (`zlang.corpus.*`). Besides the expected outcome, the runner rejects a
`ZLANG1000` diagnostic: the compiler must never give up without describing the input.

## Cross-cutting invariants

| Test | Property |
| --- | --- |
| `zlang.corpus.determinism` | two emissions of the same source are byte-identical |
| `zlang.corpus.compiles_c` | every emitted translation unit builds with `-std=c11 -Wall -Wextra -Werror` |
| `zlang.corpus.certificates` | every certificate verifies, and a tampered copy is rejected |
| `zlang.corpus.wasm_differential` | the native driver and `site/public/compiler/zc.wasm` emit identical C |
| `zlang.corpus.check_matches_emit` | `zlang check` accepts and rejects exactly what `--emit-c` does |

The differential test is the artifact-freshness guard: when the compiler core changes, the browser
build must be rebuilt with `tools/wasm/build-zc-wasm.sh`, or the test fails. It needs `node`; without
it the test skips. Sources that need the module assembler (`@app/*`, `@native/*`, project entries) are
skipped because the browser entry compiles a single file.

## Known divergence

The native driver resolves module and standard imports through the project assembler, which removes
them from the program before the emitter runs. The browser entry compiles a single file and never
runs that assembler, so it keeps the import statements: it activates `@stdlib/concurrent` macros from
those imports and rejects an import nested in a function. The differential test lists the concurrent
namespace as a known divergence and counts it, so the number cannot grow unnoticed.

## `zlang check`

`zlang check` runs every stage `--emit-c` runs, including the emitter, and discards the output. A
program accepted by one is accepted by the other; emitter-level rejections such as `ZLANG3010` are
reported by both.

## See also

- [Diagnostics](/docs/compiler/diagnostics)
- [Lifecycle certificates](/docs/compiler/certificates)
- [Emitted C](/docs/compiler/emitted-c)
