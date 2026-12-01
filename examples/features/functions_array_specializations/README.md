# Array function shapes

Two functions, each with the shape of its array parameter in the signature.

This example exercises:

- `clone array[N] T` parameters, with the shape part of the contract;
- two functions whose parameters have different ranks in the same unit;
- one generated C function per declaration, with the canonical shape type;
- a scalar return type on a function that takes an array;
- reading a parameter with the rank its signature declares.
