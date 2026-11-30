---
title: spawn
description: Starts a thread and returns a result_type<thread, status_code>.
domain: concurrent
kind: function
status: implemented
stateful: true
opaque: true
canonical_symbols:
  - zlang_std_concurrent_spawn
activation_macros:
  - ZLANG_STD_CONCURRENT_SPAWN
---

# spawn

## Summary

Starts a thread and returns a result_type<thread, status_code>.

## Import

```zlang
import { spawn } from "@stdlib/concurrent";
```

## Signature

```zlang
function spawn(...): result_type<thread, status_code>
```

## Result

The canonical C symbol is `zlang_std_concurrent_spawn`. The returned value has type `thread` and the error type is `status_code`. Use `.get()`, `.is_ok()` and `.message()` on the `result_type` value.

## See also

- [concurrent domain](/docs/standard-library/namespaces/concurrent)
