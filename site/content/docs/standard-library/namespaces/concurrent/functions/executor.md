---
title: executor
description: Creates an executor and returns its handle in a result_type<executor, status_code>.
domain: concurrent
kind: function
status: implemented
stateful: true
opaque: true
canonical_symbols:
  - zlang_std_concurrent_executor
activation_macros:
  - ZLANG_STD_CONCURRENT_EXECUTOR
---

# executor

## Summary

Creates an executor and returns its handle in a result_type<executor, status_code>.

## Import

```zlang
import { executor } from "@stdlib/concurrent";
```

## Signature

```zlang
function executor(...): result_type<executor, status_code>
```

## Result

The canonical C symbol is `zlang_std_concurrent_executor`. The returned value has type `executor` and the error type is `status_code`. Use `.get()`, `.is_ok()` and `.message()` on the `result_type` value.

## See also

- [concurrent domain](/docs/standard-library/namespaces/concurrent)
