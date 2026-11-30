---
title: Lifecycle certificates
description: Deterministic proof certificates emitted with generated C.
navigation:
  title: Lifecycle certificates
---

# Lifecycle certificates

A lifecycle certificate is a deterministic JSON document that binds generated C to the ownership
plan used to produce it. It is emitted with `--certificate PATH` or `compiler.certificate` in
`zlang.yaml`.

## Definition of done

| Stage | Definition of done |
| --- | --- |
| C0 | `zlang <source> --certificate PATH` writes canonical JSON with toolchain version, language version, assembled-source hash, generated-C hash and lifecycle plan. |
| C1 | `zlang_verify --certificate PATH --source PATH --c PATH` recomputes both hashes and exits zero only for a valid certificate. |
| C2 | The verifier checks schema version, unique positive owner IDs, valid release owner indices, stable block/value IDs, unique specialization keys, valid summaries and CFG counts. |
| C3 | Tampered certificates, mismatched sources, mismatched C and malformed JSON fail with stable messages. |
| C4 | Positive and negative certificate tests run in CTest and inside `verify_all.sh`. |

## Hash contract

Hashes use 64-bit zlang-rot64 over exact bytes. This is a deterministic integrity digest, not a
cryptographic signature. The certificate proves internal consistency of a compilation result; it
does not authenticate the compiler binary.

## Verifier

`zlang_verify` is independent of emission. It reads only the certificate, source bytes and C bytes.
It never invokes the compiler and never trusts the certificate's own claim about hashes.

## See also

- [Lifecycle explorer](/docs/compiler/lifecycle-explorer)
- [Heap lifecycle](/docs/compiler/heap-lifecycle)
