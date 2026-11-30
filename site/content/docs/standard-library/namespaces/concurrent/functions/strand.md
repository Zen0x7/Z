---
title: strand
description: Creates a strand over an executor and returns its handle in a result_type<strand, status_code>.
domain: concurrent
kind: function
status: implemented
stateful: true
opaque: true
canonical_symbols:
  - zlang_std_concurrent_strand
activation_macros:
  - ZLANG_STD_CONCURRENT_STRAND
---

# strand

## Summary

Creates a strand over an executor and returns its handle in a result_type<strand, status_code>.

## Import

```zlang
import { strand } from "@stdlib/concurrent";
```

## Signature

```zlang
function strand(...): result_type<strand, status_code>
```

## Result

The canonical C symbol is `zlang_std_concurrent_strand`. The returned value has type `strand` and the error type is `status_code`. Use `.get()`, `.is_ok()` and `.message()` on the `result_type` value.

## See also

- [concurrent domain](/docs/standard-library/namespaces/concurrent)
