---
title: Diagnostics
description: Compiler error format, semantic codes and runtime trap codes.
navigation:
  title: Diagnostics
---

# Diagnostics

The compiler prints errors with a stable code and a source location. For this source:

```zlang
function main(): clone int32 {
    stack int32 value = 1 @ 2;
    return 0;
}
```

`zlang` prints:

```console
main.zlang:2:23: error[ZLANG1003]: invalid character
main.zlang:1:1: error[ZLANG1001]: module source has invalid tokens
```

Each line gives a file, line, column and code. `zlang` can print more than one diagnostic for one source file. Match on the code; the message text is not a stable API.

## Common semantic codes

| Code | Meaning |
| --- | --- |
| `ZLANG1000` | Internal compiler failure |
| `ZLANG1001` | Unexpected token |
| `ZLANG1002` | Unterminated string |
| `ZLANG1003` | Invalid character |
| `ZLANG1004` | Unsupported construct or placement |
| `ZLANG2001` | Literal out of range |
| `ZLANG2002` | Duplicate declaration |
| `ZLANG2003` | Undefined identifier |
| `ZLANG2004` | Type mismatch |
| `ZLANG2005` | Shadowed declaration |
| `ZLANG2006` | Explicit string capacity required |
| `ZLANG2007` | Non-exhaustive match |
| `ZLANG2008` | Default hides unhandled variants (warning) |
| `ZLANG3001` | Unbounded array |
| `ZLANG3002` | Unused array capacity (warning) |
| `ZLANG3003` | Initializer too long |
| `ZLANG3004` | Unnecessary reference parameter (warning) |
| `ZLANG3005` | Static container conflict |
| `ZLANG3006` | Stack overflow |
| `ZLANG3007` | Move downgrade (warning) |
| `ZLANG3008` | View escape |
| `ZLANG3009` | Shared static nesting (warning) |
| `ZLANG3010` | Illegal move |
| `ZLANG3011` | Heap control-flow lifetime violation |
| `ZLANG3012` | Thread is never joined |
| `ZLANG3013` | Unsupported `spawn` argument |
| `ZLANG3014` | Ownership leak on this return |
| `ZLANG3015` | Ownership double release |
| `ZLANG3016` | Borrowed owner crosses into a spawned domain |
| `ZLANG3017` | Invalid native move |
| `ZLANG3018` | Invalid lock order |
| `ZLANG3019` | Specialization capacity exceeded |
| `ZLANG3020` | Shared heap ownership cycle |
| `ZLANG3021` | Heap declaration requires `unique` or `shared` |
| `ZLANG3022` | Recursion requires the `recursive` annotation |
| `ZLANG3023` | Weak heap handle used after its shared owner |

Warnings use the `warning` prefix and do not stop compilation. `zlang explain ZLANGnnnn` prints the
meaning and a suggested fix for every code in this table.

## Runtime traps

Generated C uses fixed trap codes:

| Code | Meaning |
| --- | --- |
| `1` (`ZLANG_TRAP_OVERFLOW`) | overflow |
| `2` (`ZLANG_TRAP_BOUNDS`) | bounds |
| `3` (`ZLANG_TRAP_CAPACITY`) | capacity |
| `4` (`ZLANG_TRAP_INVALID_ARGUMENT`) | invalid argument |
| `5` (`ZLANG_TRAP_DIVISION_BY_ZERO`) | division by zero |

Generated code never formats an error string at runtime.
