---
title: Overview
description: Catalog of functions exported by @stdlib/concurrent.
domain: concurrent
kind: catalog
status: implemented
navigation:
  title: Overview
---

# Functions

`@stdlib/concurrent` exposes `executor`, `strand`, `make_strand`, `work_guard`, `spawn`, `post`,
`after` and `join`. Every entry returns `result_type<T, status_code>`.

## Catalog

| Name | Canonical signature | C symbol | Macro |
| --- | --- | --- | --- |
| [`executor`](/docs/standard-library/namespaces/concurrent/functions/executor) | `executor()` | `zlang_std_concurrent_executor` | `ZLANG_STD_CONCURRENT_EXECUTOR` |
| [`strand`](/docs/standard-library/namespaces/concurrent/functions/strand) | `strand(executor)` | `zlang_std_concurrent_strand` | `ZLANG_STD_CONCURRENT_STRAND` |
| [`make_strand`](/docs/standard-library/namespaces/concurrent/functions/make_strand) | `make_strand(executor)` | `zlang_std_concurrent_strand` | `ZLANG_STD_CONCURRENT_STRAND` |
| [`work_guard`](/docs/standard-library/namespaces/concurrent/functions/work_guard) | `work_guard()` | `zlang_std_concurrent_work_guard` | `ZLANG_STD_CONCURRENT_WORK_GUARD` |
| [`spawn`](/docs/standard-library/namespaces/concurrent/functions/spawn) | `spawn(task, ...)` | `zlang_std_concurrent_spawn` | `ZLANG_STD_CONCURRENT_SPAWN` |
| [`post`](/docs/standard-library/namespaces/concurrent/functions/post) | `post(target, task, ...)` | `zlang_std_concurrent_post` | `ZLANG_STD_CONCURRENT_POST` |
| [`after`](/docs/standard-library/namespaces/concurrent/functions/after) | `after(executor, delay, task, ...)` | `zlang_std_concurrent_timer` | `ZLANG_STD_CONCURRENT_TIMER` |
| [`join`](/docs/standard-library/namespaces/concurrent/functions/join) | `join(thread)` | `zlang_std_concurrent_join` | `ZLANG_STD_CONCURRENT_JOIN` |

`strand` and `make_strand` share one C symbol and one macro. `after` registers the timer through
`zlang_std_concurrent_timer`.

## Result contract

`executor`, `strand`, `make_strand`, `work_guard` and `spawn` return their handle as `T` with
`STATUS_SUCCESS`. `post`, `after` and `join` return `result_type<void, status_code>`. `code` carries
the `status_code`; a failed helper reports `STATUS_INVALID_ARGUMENT` or the matching I/O status.

## Pages at this level

- [executor](/docs/standard-library/namespaces/concurrent/functions/executor)
- [strand](/docs/standard-library/namespaces/concurrent/functions/strand)
- [make_strand](/docs/standard-library/namespaces/concurrent/functions/make_strand)
- [work_guard](/docs/standard-library/namespaces/concurrent/functions/work_guard)
- [spawn](/docs/standard-library/namespaces/concurrent/functions/spawn)
- [post](/docs/standard-library/namespaces/concurrent/functions/post)
- [after](/docs/standard-library/namespaces/concurrent/functions/after)
- [join](/docs/standard-library/namespaces/concurrent/functions/join)
- [concurrent domain](/docs/standard-library/namespaces/concurrent)
