# Starter project

A small Zlang project built with the current compiler. It demonstrates:

- `app/` containing only `.zlang` sources;
- a separate logical module in `app/math.zlang`;
- a native bridge declared in `mathutil/api.zlang` and implemented in
  `mathutil/bridge/mathutil.c`;
- generated C in `build/app.c`, an embedded runtime in `build/include/zlang` and the executable in
  `bin/app`;
- replaceable allocator hooks in `bootstrap/bootstrap.h` and `bootstrap/bootstrap.c`;
- `compiler.max_specializations`, `compiler.c_output`, `compiler.executable_output`,
  `compiler.bootstrap_header`, `compiler.include_dirs` and `compiler.sources` in `zlang.yaml`;
- `unique heap`, `shared heap` and `recursive function`;
- explicit execution imported from `@stdlib/concurrent`.

## Build and run

From this directory, with `zlang` on `PATH`:

```sh
zlang app/app.zlang
./bin/app
```

From a repository checkout, use the locally built driver:

```sh
ZLANG_CC=clang ../build/tools/zc/zlang app/app.zlang
./bin/app
```

Expected output:

```text
factorial(5) = 120
scale_value(7, 6) = 42
heap_demo() = 30
task 1
task 2
task 3
```

Task order for different strands may vary; the three `task` lines always appear before the program
exits.

## IDEs

`CMakeLists.txt` exposes the sources and embedded headers to CLion and other CMake-aware IDEs. The
target invokes the universal driver, so the IDE uses the same generated C and build flags as the
command line:

```sh
cmake -S . -B cmake-build -DZLANG_EXECUTABLE=/path/to/zlang
cmake --build cmake-build --target zlang_app
```

`bin/app` and `build/app.c` are generated files. `mathutil/bridge/mathutil.h` is regenerated from
the bodiless declarations in `mathutil/api.zlang`; `mathutil/bridge/mathutil.c` is user-owned and
never overwritten.
