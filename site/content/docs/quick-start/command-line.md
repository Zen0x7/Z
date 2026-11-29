---
title: Command line
description: zlang invocation forms, project setup and output files.
navigation:
  title: Command line
---

# Command line

`zlang` is the universal driver: it compiles sources and scaffolds projects.

```console
zlang init .                              # scaffold a project in the current directory
zlang input.zlang --emit-c                # write input.c
zlang input.zlang                         # write input.c and build a native executable
zlang input.zlang --emit-c --disable-comments # omit source comments from input.c
zlang input.zlang --timing                # instrument registered stdlib calls
zlang input.zlang --dump                  # enable bounded result dump storage
zlang input.zlang --dump-lifetime          # print the static lifetime plan
zlang input.zlang --dump-lifetime=json  # machine-readable lifetime plan
```

`init` creates `app/app.zlang`, `zlang.yaml`, `native/zlang/runtime.h`, `native/app/bootstrap.h`,
`native/app/bootstrap.c`, and ignore files for `bin/` and `build/`. The bootstrap hooks are the
replacement point for a custom allocator. The driver is `zlang` and new projects use the `.zlang` extension.

With `--emit-c`, `zlang` stops after the C emitter. Without it, the driver calls `$ZLANG_CC`, or `cc` on POSIX and `cl` on Windows.

`--timing` defines `ZLANG_STD_RESULT_TIMING` and instruments registered standard library calls.
Without it, `time()` returns `0` and no clock read is emitted. `--dump` defines
`ZLANG_STD_RESULT_DUMP` and adds bounded storage for `dump()`. Without it, `dump()` returns the
empty view. The flags are independent and can be combined.

## Diagnostics

Errors use one form:

```console
main.zlang:3:9: error[ZLANG3001]: unbounded array 'values' requires an explicit capacity.
```

The file, line and column point to the source construct. The code is stable and can be matched by scripts.

## See also

- [Emit C](/docs/compiler/emitted-c)
- [Diagnostics](/docs/compiler/diagnostics)
