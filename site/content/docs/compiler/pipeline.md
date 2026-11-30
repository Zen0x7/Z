---
title: Pipeline
description: Lexer, parser, semantics, planner and emitter.
navigation:
  title: Pipeline
---

# Pipeline

```console
source.zlang
  -> lexer          tokens and copied text
  -> parser         flat AST
  -> semantics      names, types and diagnostics
  -> planner        storage for each declaration
  -> emitter        C11 source
  -> C compiler     native executable
```

The lexer copies identifiers and strings into scratch storage. The parser writes statements and expressions into flat arrays. Semantic analysis binds names and records diagnostics. The planner chooses storage. The emitter appends C text to a caller-provided buffer.

## Why stages are separate

Each stage can be tested on its own. Data crossing a stage boundary is owned by the caller, so sanitizers can see it.

## See also

- [Memory plan](/docs/compiler/memory-plan)
- [Emitted C](/docs/compiler/emitted-c)

## Specialization limit

`zlang.yaml` accepts a top-level `compiler:` section:

```yaml
compiler:
  max_specializations: 512
```

The default is 512. Reaching the limit is a stable error (`ZLANG3019`). Each reachable combination
of function, move mask, type, storage outer, element storage, rank, extents and result category gets
its own C body.

Specialization growth is configurable:

```yaml
compiler:
  max_specializations: 512
  specialization_growth: true
```

`max_specializations: 0` means no configured cap. With growth enabled the emitter grows its
function table dynamically until memory is exhausted; with growth disabled reaching the cap is
`ZLANG3019`.
