---
title: Lifecycle explorer
description: Stable owner, value, CFG and specialization data emitted by --dump-lifetime.
navigation:
  title: Lifecycle explorer
---

# Lifecycle explorer

`zlang <source> --dump-lifetime` prints the ownership plan. Add `=json` for a machine-readable form:

```sh
zlang app/app.zlang --dump-lifetime=json
```

The JSON top level contains:

- `owners`: stable `id`, name, optional field, source function, scope, move mask, transfer flag,
  element-heap flag and thread domain (`0` main, `1` spawned, `2` native).
- `releases`: owner index, source line, fallthrough flag, move mask, CFG `block` and `value` IDs.
- `summaries`: per specialization `function`, `mask`, `consumed`, `returned`, `borrowed`,
  `native_escape` and `valid`.
- `specializations`: derived key with function, move mask, type, outer storage, element storage,
  rank, extents, result category and source line.
- `cfg`: node count, edge count, post-dominator count and exit count.

The explorer is a diagnostic view of the same plan consumed by the emitter. It does not allocate or
execute the program.
