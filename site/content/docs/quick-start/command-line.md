---
title: Command line
description: zlang invocation forms, project setup, output paths and release bundles.
navigation:
  title: Command line
---

# Command line

`zlang` is the universal driver: it compiles sources and scaffolds projects.

```console
zlang init .                                      # scaffold a self-contained project
zlang check app/app.zlang                         # every stage except writing files; accepts exactly what --emit-c accepts
zlang explain ZLANG3016                           # print a diagnostic explanation
zlang input.zlang --emit-c                        # write input.c next to the source
zlang input.zlang --emit-c --c-output build/app.c # choose the generated C path
zlang input.zlang --output bin/app                # choose the executable path
zlang input.zlang --disable-comments              # omit source comments from generated C
zlang input.zlang --tto                           # run the trusted transformation pass
zlang input.zlang --timing                        # instrument registered stdlib calls
zlang input.zlang --dump                          # enable bounded result dump storage
zlang input.zlang --dump-lifetime                 # print the static lifetime plan
zlang input.zlang --dump-lifetime=json            # machine-readable lifetime plan
zlang input.zlang --emit-ast                       # print the parsed program as JSON
```

`--c-output` and `--output` override `compiler.c_output` and `compiler.executable_output` in
`zlang.yaml`. Relative paths resolve from the project root. Parent directories are created
automatically.

`init` creates `app/app.zlang`, `bootstrap/bootstrap.h`, `bootstrap/bootstrap.c`, `CMakeLists.txt`,
`zlang.yaml`, the embedded runtime under `build/include/zlang`, and ignore files for `bin/` and
`build/`. `bootstrap/` is outside `app/` and carries the replaceable allocator hooks. The runtime
is copied into the project, so a generated project does not download headers.

A source without `main` and without top-level statements is a library unit: the driver writes
`<stem>.c` and prints `note: no main function; wrote library unit <stem>.c` instead of invoking the C
compiler. Snippets of statements still get a generated `int main(void)`.

Without explicit output paths, an unconfigured source writes `<stem>.c` and the native executable
next to the source. With `--emit-c`, the driver stops after C generation. Otherwise it calls
`$ZLANG_CC`, or `cc` on POSIX and `cl` on Windows. The driver searches, in order, the project's
`build/include`, `ZLANG_INCLUDE_DIR`, and the include directory relative to an installed driver.

`--timing` defines `ZLANG_STD_RESULT_TIMING`; without it, `time()` returns `0` and emits no clock
read. `--dump` defines `ZLANG_STD_RESULT_DUMP`; without it, `dump()` returns the empty view. The
flags are independent and can be combined.

### The AST dump

`--emit-ast` writes the parsed program as JSON and exits. The document mirrors the compiler's arrays:
one object per statement and one per expression, each with its kind name, source position and the
indices that link them (`body_start`/`body_count`, `left`, `right`, `arguments`, `moves`). An absent
expression is `null`, never a sentinel index, and a consumer rebuilds the tree by following those
indices. Field names are stable and only ever gain entries.

## Release bundles

`scripts/package_release.sh` creates a versioned bundle with the driver, public headers,
`install.sh`, `starter.tar.gz` and a short README. From an extracted bundle:

```console
./install.sh --prefix /path/to/prefix
export PATH="/path/to/prefix/bin:$PATH"
zlang init hello
```

`install.sh` writes `bin/zlang`, `include/zlang` and `share/zlang/starter.tar.gz` under the prefix.
Tag pushes produce these assets through the release workflow.

## Diagnostics

Errors use one form:

```console
main.zlang:3:9: error[ZLANG3001]: unbounded array 'values' requires an explicit capacity.
```

The file, line and column point to the source construct. The code is stable and can be matched by
scripts. See the [diagnostic table](/docs/specification/diagnostics) for the complete code list.

## See also

- [Start a project](/docs/quick-start/project)
- [Emitted C](/docs/compiler/emitted-c)
- [Diagnostics](/docs/compiler/diagnostics)
