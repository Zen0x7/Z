---
title: parse_int32
description: Parse a bounded decimal string into an int32 result.
domain: strings
kind: function
status: implemented
stateful: false
opaque: true
canonical_symbols:
  - zlang_std_strings_parse_int32
activation_macros:
  - ZLANG_STD_STRINGS_PARSE_INT32
---

# parse_int32

## Summary

`parse_int32` converts a bounded decimal view into an `int32` and reports the outcome in a canonical
`result_type<int32, status_code>`.

## Import

```zlang
import { parse_int32 } from "@std/strings";
```

## Signature

```zlang
function parse_int32(clone string value): result_type<int32, status_code>
```

## Result

`value` is the parsed integer, `code` is `STATUS_SUCCESS` on success or `STATUS_INVALID_ARGUMENT`
for empty input, a lone sign, a non-digit byte or an out-of-range magnitude, and `what` is the
bounded status message. The helper never traps on malformed input; it returns a status instead.

## Bounds and ownership

The argument is a borrowed view. The helper reads at most `length_` bytes, allocates nothing and
keeps no reference to the input. An optional leading `-` is accepted; `+`, whitespace and trailing
bytes are rejected. The accepted range is `INT32_MIN` to `INT32_MAX`.

## Generated C

```c
zlang_std_result_i32_status_t app_local_value =
    zlang_std_strings_parse_int32(app_local_text);
```

## Example

```zlang
import { parse_int32 } from "@std/strings";
import { write } from "@std/io";

function main(): clone int32 {
    stack result_type<int32, status_code> parsed = parse_int32("42");
    write(parsed.get());
    return 0;
}
```

## See also

- [format_int32](/docs/standard-library/namespaces/strings/functions/format_int32)
- [strings domain](/docs/standard-library/namespaces/strings)
