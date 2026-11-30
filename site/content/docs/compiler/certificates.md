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
| C3b | The verifier rebuilds the control-flow graph from `cfg.pairs` and rejects any plan that releases the same owner twice on one path. |
| C4 | Positive and negative certificate tests run in CTest and inside `verify_all.sh`. |

## Control-flow proof

The certificate records every analyzed CFG edge as a `[from, to]` pair plus the node of each
release. The verifier replays reachability from the entry node and rejects a certificate when one
release of an owner can reach another release of the same owner: that path would release the handle
twice. When the graph does not fit in the certificate capacity, `cfg.complete` is `0` and
verification fails closed instead of accepting an unproven plan.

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

## Coverage limits

A certificate describes the releases the lifetime plan produced. A unit whose heap declarations live
at the top level, outside any function, has no owners in the plan: those statements become the
synthetic `main`, and the plan does not model that scope yet. Instead of writing a certificate that
claims completeness while the emitted C still releases, the driver refuses:

```console
$ zlang top.zlang --emit-c --certificate top.cert
error: cannot write the certificate top.cert: the emitted C performs more heap releases than the
lifetime plan describes; declare heap values inside a function to certify this unit
```

Declaring the heap value inside a function makes the unit certifiable. `zlang.corpus.certificates`
checks every corpus entry: each one verifies, and a tampered copy is rejected.
