---
title: Lexical rules
description: Identifiers, keywords, literals and comments.
navigation:
  title: Lexical rules
---

# Lexical rules

Identifiers start with a letter or underscore. They continue with letters, digits or underscores.

The lexer reserves the following words, so none of them can name a variable, function,
parameter or field:

```text
after arguments array atomic_int32 atomic_int64 atomic_uint32 atomic_uint64 auto boolean break
case clone const constructor continue default do double else enum executor false float for
foreach from function heap if implements import in int32 int64 interface join jump length
make_strand match move mutex post recursive reference repeat requires return shared shared_lock
shared_mutex spawn stack static strand string struct switch synchronized thread thread_local
timer trait true uint32 uint64 unique unique_lock use variant view weak while work_guard
```

Output is a standard library function, not a keyword. Import it with `import { write } from "@std/io";`.

## Literals

Signed 32-bit literals are decimal. `uint32` literals end in `u` or `U`. `int64` literals end in `i64` or `I64`, and `uint64` literals end in `u64` or `U64`. Floating literals use a decimal point or an exponent; `f` or `F` marks a `float`. The declarations below appear inside a function.

```zlang
stack int32 count = 10;
stack uint32 limit = 3U;
stack int64 big = 9000000000i64;
stack uint64 wide = 18000000000000000000u64;
stack double ratio = 0.5;
stack float measure = 1.5f;
```

Strings use double quotes and support the escapes `\"`, `\\`, `\n` and `\t`.

## Comments

Line comments start with `//`. Block comments run from `/*` to `*/`. The emitter writes them back near the construct they document.

Names beginning with `zlang`, `_zlang` or `ZLANG` belong to generated C and are rejected.
