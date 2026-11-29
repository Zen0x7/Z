---
title: Start a project
description: Scaffold a Zlang project with zlang init and understand the generated files.
navigation:
  title: Start a project
---

# Start a project

Run `zlang init .` in an empty directory, or pass a path to create one:

```console
mkdir hello-zlang
cd hello-zlang
zlang init .
```

The scaffold is:

```text
app/app.zlang
zlang.yaml
native/zlang/runtime.h
native/app/bootstrap.h
native/app/bootstrap.c
bin/.gitignore
build/.gitignore
```

`app/app.zlang` is the entry source. `zlang.yaml` is the only project configuration file.
`native/zlang/runtime.h` wires the project allocator into the public runtime. The bootstrap hooks
default to `malloc` and `free` and are the replacement point for a custom allocator:

```c
void *zlang_project_acquire(size_t size);
void zlang_project_release(void *pointer);
```

`zlang` never writes into an existing scaffold file, so regenerating a project is safe. A legacy
`z.yaml` file is removed when a project is initialized.

## Build and run

From the project root:

```console
zlang app/app.zlang
./app/app
```

The driver writes `app/app.c` and calls `$ZLANG_CC`, or `cc` on POSIX and `cl` on Windows. Use
`--emit-c` to stop after C generation:

```console
zlang app/app.zlang --emit-c
```

The generated C includes the project's `native/zlang/runtime.h` through the runtime include path.
See [Command line](/docs/quick-start/command-line) for all flags and
[Interoperability](/docs/specification/interoperability) for `zlang.yaml`.
