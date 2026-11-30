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

These names come from the standard library. The compiler lowers them to internal ownership and
CFG nodes, but they are not language keywords.
