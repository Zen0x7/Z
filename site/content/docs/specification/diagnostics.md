---
title: Diagnostics
description: Diagnostic format, stable codes and source locations.
navigation:
  title: Diagnostics
---

# Diagnostics

Diagnostics use this form:

```text
file:line:column: error[ZLANGxxxx]: message
```

`warning[ZLANGxxxx]` is used for warnings. Line and column numbers are one-based and point at the source construct that caused the diagnostic.

A non-zero exit always prints at least one diagnostic. `ZLANG1000` means the compiler failed without describing the source: it is a compiler bug, and its line and column are `0:0`.

## Classes

| Range | Class |
| --- | --- |
| `ZLANG1xxx` | Syntax |
| `ZLANG2xxx` | Type |
| `ZLANG3xxx` | Resource and allocation |

## Stable codes

| Code | Meaning |
| --- | --- |
| `ZLANG1000` | internal compiler failure (never describes user code) |
| `ZLANG1001` | unexpected token |
| `ZLANG1002` | unterminated string |
| `ZLANG1003` | invalid character |
| `ZLANG1004` | unsupported construct |
| `ZLANG2001` | literal out of range |
| `ZLANG2002` | duplicate declaration |
| `ZLANG2003` | undefined identifier |
| `ZLANG2004` | type mismatch |
| `ZLANG2005` | shadowed declaration |
| `ZLANG2006` | string capacity required |
| `ZLANG2007` | non-exhaustive match |
| `ZLANG2008` | `default` hides unhandled variants (warning) |
| `ZLANG3001` | unbounded array |
| `ZLANG3002` | unused capacity warning |
| `ZLANG3003` | initializer too long |
| `ZLANG3004` | unnecessary reference parameter |
| `ZLANG3005` | static container conflict |
| `ZLANG3006` | stack overflow |
| `ZLANG3007` | move downgrade warning |
| `ZLANG3008` | view escape |
| `ZLANG3009` | shared static nesting warning |
| `ZLANG3010` | illegal move |
| `ZLANG3011` | heap control-flow lifetime violation |
| `ZLANG3012` | unjoined thread handle |
| `ZLANG3013` | unsupported spawn or async argument |
| `ZLANG3014` | heap owner would leak on this return |
| `ZLANG3015` | heap owner would be released twice |
| `ZLANG3016` | borrowed owner crosses into spawned domain |
| `ZLANG3017` | native move requires an owned heap handle |
| `ZLANG3018` | nested lock order is not strictly increasing |
| `ZLANG3019` | specialization capacity exceeded |
| `ZLANG3020` | shared heap ownership cycle |
| `ZLANG3021` | heap requires unique or shared ownership |
| `ZLANG3022` | recursion requires the `recursive` annotation |
| `ZLANG3023` | weak handle read outside `upgrade()` |
| `ZLANG3024` | a struct contains itself by value |

`zlang explain ZLANGnnnn` prints the meaning and a short remedy for every code in this table, and
`zlang check <source>` runs the whole front end plus the lifetime plan without emitting C.
`ZLANG3014`–`ZLANG3023` are produced by the CFG ownership pass. Exact messages are stable; the
negative corpus checks both the code and the one-based line and column for every fixture.

Legacy postfix array declarations and reserved identifiers use `ZLANG1004`. Invalid generic applications, duplicate type parameters and exhausted generic capacity are reported through the syntax, type and resource classes.

Resource errors point at the declaration that needs a limit, not at a later use:

```text
main.zlang:3:9: error[ZLANG3001]: unbounded array 'values' requires an explicit capacity.
```

`ZLANG3002` is a warning and does not stop compilation. The compiler may emit more than one diagnostic, but it must not generate C for a program that has any error.
