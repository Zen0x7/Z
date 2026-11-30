---
title: format_int32
description: Format an int32 as decimal into caller-owned bounded storage.
domain: strings
kind: function
status: implemented
stateful: false
opaque: true
canonical_symbols:
  - zlang_std_strings_format_int32
activation_macros:
  - ZLANG_STD_STRINGS_FORMAT_INT32
---

# format_int32

## Summary

`format_int32` writes the decimal form of an `int32` into caller-owned bounded storage and returns
the transferred byte count in a canonical `result_type<int32, status_code>`.

## Import

```zlang
import { format_int32 } from "@std/strings";
```

## Signature

```zlang
function format_int32(clone int32 value, reference string destination): result_type<int32, status_code>
```

## Result

`value` is the number of bytes written on success, or the required byte count when the destination
is too small; `code` is `STATUS_SUCCESS`, or `STATUS_CAPACITY` when the destination cannot hold the
digits plus the terminating NUL. `what` is the bounded status message.

## Bounds and ownership

The destination must be a bounded `string[N]` declared with explicit capacity. The helper writes at
most `N` bytes including the terminating NUL, updates the destination length and keeps no reference
to it. The representation is optional minus sign followed by decimal digits, with no leading zeros
except for `0` itself.

## Generated C

```c
zlang_std_result_i32_status_t app_local_written =
    zlang_std_strings_format_int32(app_local_value, &app_local_text,
                                   app_local_text_storage, 16U);
```

## Example

```zlang
import { format_int32 } from "@std/strings";
import { write } from "@std/io";

function main(): clone int32 {
    stack string[16] text;
    stack result_type<int32, status_code> written = format_int32(42, text);
    write(written.get());
    write(" bytes: ");
    write(text);
    return 0;
}
```

## See also

- [parse_int32](/docs/standard-library/namespaces/strings/functions/parse_int32)
- [write](/docs/standard-library/namespaces/io/functions/write)
