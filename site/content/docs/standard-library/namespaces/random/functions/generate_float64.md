---
title: generate_float64
description: Generate a double inside a floating-point range.
domain: random
kind: function
status: implemented
stateful: true
opaque: true
canonical_symbols:
  - zlang_std_random_generate_float64
activation_macros:
  - ZLANG_STD_RANDOM_GENERATE_FLOAT64
---

# generate_float64

## Summary

`generate_float64` reports one 64-bit floating-point value from a caller-specified range in `result_type<double, status_code>`.

## Import

```zlang
import { generate_float64 } from "@std/random";
```

## Signature

```zlang
function generate_float64(clone double low, clone double high): result_type<double, status_code>
```

Both parameters are passed by value.

## Parameters

| Name | Type | Mode | Meaning |
| --- | --- | --- | --- |
| `low` | `double` | clone | Lower bound of the range |
| `high` | `double` | clone | Upper bound of the range |

`low` must not be greater than `high`, and both bounds must be finite.

## Result

`value`/`get()` holds one `double` from the range `[from, to)` before floating-point rounding. `code` is a `status_code` set to `STATUS_SUCCESS` for valid bounds, and `what` is a bounded read-only view of the fixed status message. The C helper returns `zlang_std_result_f64_status_t`, not a bare `double`. The implementation takes one runtime draw as a fraction below 1 and computes `from + (to - from) * fraction`. Do not expect a specific value or sequence.

## Bounds and ownership

Both bounds are values. The generator changes the injected runtime context and does not allocate.

## Errors and traps

`low > high` or a non-finite bound traps with `ZLANG_TRAP_INVALID_ARGUMENT` (code 4). A non-finite computed range traps with the same code. Generated C terminates through the runtime trap sink, and a trapped call returns no result. There is no recoverable error status: every returned `code` is `STATUS_SUCCESS`.

## State and concurrency

The registry marks `generate_float64` as stateful and opaque. Each call advances one shared runtime context; two calls with the same bounds are legal and advance that context in order. The helper advances the injected pseudo-random state; it does not read an OS entropy source. The emitter passes the context as a hidden argument to generated functions that call the generator, including a Zlang-declared `main`. No mutable global holds the state. The API gives no thread-safety guarantee for sharing one context.

## Generated C

`import { generate_float64 } from "@std/random";` activates `ZLANG_STD_RANDOM_GENERATE_FLOAT64`:

```c
#define ZLANG_STD_RANDOM_GENERATE_FLOAT64
```

The emitted preamble also includes `<zlang/runtime/runtime.h>`. That header includes `zlang/standard/random/state.h` and `zlang/standard/random/generate_float64.h`. The header defines `zlang_std_random_generate_float64(zlang_runtime_context_t *context, double from, double to)` as a `ZLANG_STATIC_INLINE` wrapper returning `zlang_std_result_f64_status_t`; the injected context comes first.

Inside the emitted `app_fn_main`, this excerpt shows the local declaration and the call:

```c
int32_t app_fn_main(zlang_runtime_context_t *zlang_context) {
    zlang_std_result_f64_status_t app_local_result =
        zlang_std_random_generate_float64(zlang_context, 0.0, 1.0);
```

`app_fn_main` is the emitted C function for the Zlang `main`. `app_local_result` is the emitted name for the Zlang local `result`; its `value_` field holds the generated value, `code_` holds the status, and `what_` is the fixed message view. `zlang_context` is the hidden parameter that carries the random state into that function. The generated entry point creates the state and passes it:

```c
int main(void) {
    zlang_runtime_context_t _zlang_context = { 0x6D2B79F5U };
    return (int)app_fn_main(&_zlang_context);
}
```

`_zlang_context` is the local state object in the emitted `main`, and `zlang_runtime_context_t` is its runtime type.


## Example

```zlang
import { write } from "@std/io";
import { generate_float64 } from "@std/random";

function main(): clone int32 {
    stack result_type<double, status_code> result = generate_float64(0.0, 1.0);
    write(result.get());
    write("\n");
    return 0;
}
```

## See also

- [generate_float32](/docs/standard-library/namespaces/random/functions/generate_float32)
- [generate_int64](/docs/standard-library/namespaces/random/functions/generate_int64)
- [Functions](/docs/standard-library/namespaces/random/functions)
- [Randomness overview](/docs/standard-library/namespaces/random)
- [Generated C](/docs/standard-library/generated-c)
