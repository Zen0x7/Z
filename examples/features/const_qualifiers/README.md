# Const qualifiers

Reads a struct through a `reference const ` parameter and a scalar through a `clone const `
parameter.

This example exercises:

- mandatory `clone` or `reference` parameter qualifiers;
- read-only references to user-defined structs;
- read-only by-value scalar parameters;
- field reads through a generated pointer;
- avoiding `ZLANG3004` by using a struct reference instead of a small scalar reference.

```sh
ctest --test-dir build --output-on-failure -R zlang.examples.features.const_qualifiers
```
