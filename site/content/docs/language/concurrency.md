---
title: Concurrency
description: Threads, locks and the execution handles in @stdlib/concurrent.
navigation:
  title: Concurrency
---

# Concurrency

Zlang has no `async`/`await`. A thread is started with `spawn`, joined with `join`, and scheduled work
is posted to an execution handle imported from `@stdlib/concurrent`. Every one of those calls returns
`result_type<T, status_code>`.

## Threads and locks

```zlang
import { thread, spawn, join } from "@stdlib/concurrent";

function work() {
    return;
}

function main(): clone int32 {
    stack mutex gate;
    synchronized(gate) {
        stack result_type<thread, status_code> started = spawn work();
        stack thread worker = started.get();
        join worker;
    }
    return 0;
}
```

`thread` is the only joinable handle; an unjoined thread is `ZLANG3012`. `synchronized(gate)` takes a
`mutex` and emits one lock and one unlock around the block. `shared_mutex` supports
`unique_lock(gate)` and `shared_lock(gate)`. Taking locks out of order is `ZLANG3018`, including
across calls.

`thread_local` storage is per thread and is the only storage that combines with `spawn` state.

## Execution handles

```zlang
import { executor, make_strand, post, after, work_guard } from "@stdlib/concurrent";

function stop_task(clone executor pool) {
    pool.stop();
}

function main(): clone int32 {
    stack result_type<executor, status_code> created = executor();
    stack executor pool = created.get();
    stack result_type<strand, status_code> ordered_result = make_strand(pool);
    stack strand ordered = ordered_result.get();
    stack result_type<work_guard, status_code> guard_result = work_guard();
    stack work_guard guard = guard_result.get();

    guard.keep(pool);
    post(pool, stop_task, pool);
    post(ordered, stop_task, pool);
    after(pool, 5U, stop_task, pool);
    return 0;
}
```

- `executor` is a posting target. It does not start a thread.
- `strand` serializes the tasks posted to it.
- `after(executor, delay, task, ...)` posts a one-shot handler.
- `work_guard` keeps an executor polling while it is held.

An executor, strand, timer or work guard is never joined; only a `thread` is.

## Ownership and threads

A borrowed owner cannot cross into a spawned domain: pass it with `move` or copy a scalar. That check
is `ZLANG3016`. A `weak` handle that outlives its `shared` owner is `ZLANG3023`.

## In the browser

The playground runs single-threaded WebAssembly, so `spawn`, `join` and `synchronized` compile
against the no-thread stubs and do not run concurrently. The same program does run with real threads
when compiled natively.
