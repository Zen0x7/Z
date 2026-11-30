---
title: make_strand
description: Alias of strand; creates a strand from an executor.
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

# make_strand

## Summary

Alias of strand; creates a strand from an executor.

## Import

```zlang
import { make_strand } from "@stdlib/concurrent";
```

## Signature

```zlang
function make_strand(...): result_type<strand, status_code>
```

## Result

The canonical C symbol is `zlang_std_concurrent_strand`. The returned value has type `strand` and the error type is `status_code`. Use `.get()`, `.is_ok()` and `.message()` on the `result_type` value.

## See also

- [concurrent domain](/docs/standard-library/namespaces/concurrent)
