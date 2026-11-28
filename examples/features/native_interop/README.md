# native_interop

Shows `zlang.yaml native` declarations with a project header, include directory and C source. The Zlang
source calls the C function through `extern function ... from @native/my_math`; zlang emits a quoted
include and links the configured implementation.

The program prints `5`.
