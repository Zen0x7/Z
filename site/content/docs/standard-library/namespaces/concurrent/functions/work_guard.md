---
title: work_guard
description: Creates a work guard that keeps an executor polling.
domain: concurrent
kind: function
status: implemented
stateful: true
opaque: true
canonical_symbols:
  - zlang_std_concurrent_work_guard
activation_macros:
  - ZLANG_STD_CONCURRENT_WORK_GUARD
---

# work_guard

## Summary

Creates a work guard that keeps an executor polling.

## Import

```zlang
import { work_guard } from "@stdlib/concurrent";
```

## Signature

```zlang
function work_guard(...): result_type<work_guard, status_code>
```

## Result

The canonical C symbol is `zlang_std_concurrent_work_guard`. The returned value has type `work_guard` and the error type is `status_code`. Use `.get()`, `.is_ok()` and `.message()` on the `result_type` value.

## See also

- [concurrent domain](/docs/standard-library/namespaces/concurrent)
