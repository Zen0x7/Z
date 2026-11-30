---
title: after
description: Publishes a task after a delay in milliseconds.
domain: concurrent
kind: function
status: implemented
stateful: true
opaque: true
canonical_symbols:
  - zlang_std_concurrent_timer
activation_macros:
  - ZLANG_STD_CONCURRENT_TIMER
---

# after

## Summary

Publishes a task after a delay in milliseconds.

## Import

```zlang
import { after } from "@stdlib/concurrent";
```

## Signature

```zlang
function after(...): result_type<void, status_code>
```

## Result

The canonical C symbol is `zlang_std_concurrent_timer`. The returned value has type `void` and the error type is `status_code`. Use `.get()`, `.is_ok()` and `.message()` on the `result_type` value.

## See also

- [concurrent domain](/docs/standard-library/namespaces/concurrent)
