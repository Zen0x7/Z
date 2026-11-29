# heap

Shows runtime-owned scalar storage, call-site ownership transfer with `f(move x)`, and a moved
handle returned into a new heap binding. The compiler emits an ownership-mask variant with a pointer
parameter and a handle-return variant. The source handle is nulled after transfer, so every path can
release safely without a refcount.

The program prints `7`.

```sh
ctest --test-dir build --output-on-failure -R zlang.examples.features.heap
```
