---
title: post
description: Publishes a task to an executor or strand.
domain: concurrent
kind: function
status: implemented
stateful: true
opaque: true
canonical_symbols:
  - zlang_std_concurrent_post
activation_macros:
  - ZLANG_STD_CONCURRENT_POST
---

# post

## Summary

Publishes a task to an executor or strand.

## Import

```zlang
import { post } from "@stdlib/concurrent";
```

## Signature

```zlang
function post(...): result_type<void, status_code>
```

## Result

The canonical C symbol is `zlang_std_concurrent_post`. The returned value has type `void` and the error type is `status_code`. Use `.get()`, `.is_ok()` and `.message()` on the `result_type` value.

## See also

- [concurrent domain](/docs/standard-library/namespaces/concurrent)
