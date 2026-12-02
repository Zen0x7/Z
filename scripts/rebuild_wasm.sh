#!/usr/bin/env bash
# Rebuild the browser toolchain artifacts served from site/public/compiler/.
#
# The wasm build needs a wasm32 linker and a wasi-libc sysroot. This wrapper finds them (Emscripten
# first, then an explicit WASI sysroot, then the local unpacked toolchain used by the maintainers) so a
# stale zc.wasm is one command away instead of a multi-variable incantation.
set -euo pipefail

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
dist=$(mktemp -d)
trap 'rm -rf "${dist}"' EXIT

export ZLANG_WASM_ROOT="${ZLANG_WASM_ROOT:-${dist}}"

if ! command -v emcc >/dev/null 2>&1; then
    if [[ -z "${ZLANG_WASI_SYSROOT:-}" ]]; then
        for candidate in /tmp/wt/root/usr "${root}/.toolchain/wasi-sysroot"; do
            if [[ -f "${candidate}/include/wasm32-wasi/stdio.h" ]]; then
                ZLANG_WASI_SYSROOT="${candidate}"
                break
            fi
        done
    fi
    if [[ -z "${ZLANG_WASI_SYSROOT:-}" ]]; then
        printf 'error: no wasm toolchain found\n' >&2
        printf '  install emcc, or set ZLANG_WASI_SYSROOT and ZLANG_WASM_LLD\n' >&2
        exit 1
    fi
    export ZLANG_WASI_SYSROOT
    if [[ -z "${ZLANG_WASM_LLD:-}" ]]; then
        for candidate in "${ZLANG_WASI_SYSROOT}/lib/llvm-19/bin" /usr/lib/llvm-19/bin; do
            if [[ -x "${candidate}/wasm-ld" ]]; then
                ZLANG_WASM_LLD="${candidate}"
                break
            fi
        done
    fi
    if [[ -z "${ZLANG_WASM_LLD:-}" ]]; then
        printf 'error: wasm-ld not found; set ZLANG_WASM_LLD to its directory\n' >&2
        exit 1
    fi
    export ZLANG_WASM_LLD
    export ZLANG_WASM_CLANG="${ZLANG_WASM_CLANG:-$(command -v clang)}"
    if [[ -z "${ZLANG_WASM_BUILTINS:-}" ]]; then
        builtins=$(find "${ZLANG_WASI_SYSROOT}/lib/llvm-19/lib/clang" \
            -name libclang_rt.builtins-wasm32.a 2>/dev/null | head -n 1)
        if [[ -n "${builtins}" ]]; then
            export ZLANG_WASM_BUILTINS="${builtins}"
        fi
    fi
fi

bash "${root}/tools/wasm/build-zc-wasm.sh"
cp "${ZLANG_WASM_ROOT}/dist/zc.wasm" "${root}/site/public/compiler/zc.wasm"
if [[ -f "${ZLANG_WASM_ROOT}/dist/zc.js" ]]; then
    cp "${ZLANG_WASM_ROOT}/dist/zc.js" "${root}/site/public/compiler/zc.js"
fi
printf 'copied the browser compiler into site/public/compiler/\n'
