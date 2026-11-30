---
title: join
description: Joins a thread and returns result_type<void, status_code>.
domain: concurrent
kind: function
status: implemented
stateful: true
opaque: true
canonical_symbols:
  - zlang_std_concurrent_join
activation_macros:
  - ZLANG_STD_CONCURRENT_JOIN
---

# join

## Summary

Joins a thread and returns result_type<void, status_code>.

## Import

```zlang
import { join } from "@stdlib/concurrent";
```

## Signature

```zlang
function join(...): result_type<void, status_code>
```

## Result

The canonical C symbol is `zlang_std_concurrent_join`. The returned value has type `void` and the error type is `status_code`. Use `.get()`, `.is_ok()` and `.message()` on the `result_type` value.

## See also

- [concurrent domain](/docs/standard-library/namespaces/concurrent)
