# Starter project

A small Zlang project built with the current compiler. It demonstrates:

- a logical module bundled into the single generated C file (`app/math.zlang`);
- a native bridge declared in `app/mathutil_api.zlang` and implemented in `native/mathutil.c`;
- `compiler.max_specializations` in `zlang.yaml`;
- `unique heap`, `shared heap` and `recursive function`;
- explicit execution with `executor`, `make_strand`, `post`, `after`, `spawn` and `join`.

Build from the repository root, then from this directory:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang
cmake --build build -j
cd starter
ZLANG_CC=clang ../build/tools/zc/zlang app/app.zlang
./app/app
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
exits. `zlang` writes `app/app.c` and regenerates `native/mathutil.h` and
`native/mathutil_bridge.c`; those files are build outputs.
