---
title: concurrent
description: Explicit execution primitives imported from @stdlib/concurrent.
navigation:
  title: concurrent
---

# concurrent

```zlang
import { thread, executor, strand, post, spawn, join, after, work_guard }
    from "@stdlib/concurrent";
```

The concurrent domain exposes explicit execution. `executor` is an `io_context`-like posting
target. A `thread` calls `run()` on an executor; only the thread is joined. `post` publishes a task
to an executor or strand. `after` publishes a timer handler to an executor. `work_guard` keeps an
executor polling.

These names are reserved words. The compiler parses them as built-in calls, lowers them to runtime
entry points, and rejects a user declaration with the same name. Each name activates one macro:
`ZLANG_STD_CONCURRENT_EXECUTOR`, `_STRAND`, `_WORK_GUARD`, `_POST`, `_TIMER`, `_SPAWN` and `_JOIN`.
`strand` and `make_strand` share `ZLANG_STD_CONCURRENT_STRAND`, and `after` activates
`ZLANG_STD_CONCURRENT_TIMER`. The macros select the helpers in
`zlang/standard/concurrent/concurrent.h`.
