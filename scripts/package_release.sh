#!/usr/bin/env bash
set -euo pipefail

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
version=$(sed -n 's/^set(ZLANG_PROJECT_VERSION \([^)]*\)).*/\1/p' \
    "${root}/cmake/ZlangVersion.cmake")
if [[ -z "${version}" ]]; then
    printf 'error: cannot read the project version\n' >&2
    exit 1
fi

build_dir="${ZLANG_PACKAGE_BUILD:-${root}/build-release}"
output_dir="${ZLANG_PACKAGE_OUTPUT:-${root}/dist/zlang-${version}}"
stage="${output_dir}"

rm -rf "${stage}"
mkdir -p "${stage}"

cmake -S "${root}" -B "${build_dir}" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="${CC:-clang}" \
    -DZLANG_BUILD_TESTS=OFF
cmake --build "${build_dir}" --target zlang_driver zlang_verify_driver --parallel \
    "${ZLANG_JOBS:-$(nproc 2>/dev/null || printf '4')}"

# The install rules already produce the driver, the verifier, the public headers, the
# generated version header and the zlang::zlang CMake package, so the bundle mirrors them.
cmake --install "${build_dir}" --prefix "${stage}" --strip >/dev/null
rm -f "${stage}/include/zlang/version/version_config.h"

mkdir -p "${stage}/share/zlang"
tar -czf "${stage}/share/zlang/starter.tar.gz" -C "${root}" \
    --exclude='starter/bin/app' \
    --exclude='starter/bin/*.exe' \
    --exclude='starter/cmake-build*' \
    starter
install -m 755 "${root}/scripts/install.sh" "${stage}/install.sh"
cat > "${stage}/README.md" <<EOF
# zlang ${version}

This bundle contains the universal driver, the certificate verifier, the public headers, the
\`zlang::zlang\` CMake package and a starter project archive.

\`\`\`sh
./install.sh --prefix /path/to/prefix
\`\`\`

The installer copies \`bin/\`, \`include/zlang\`, \`lib/cmake/zlang\` and
\`share/zlang/starter.tar.gz\` under the selected prefix, so both \`zlang\` and
\`find_package(zlang CONFIG)\` work after installation.
EOF

printf 'Release bundle written to %s\n' "${stage}"
