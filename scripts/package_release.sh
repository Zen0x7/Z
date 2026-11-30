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
mkdir -p "${stage}/bin" "${stage}/include"

cmake -S "${root}" -B "${build_dir}" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="${CC:-clang}" \
    -DZLANG_BUILD_TESTS=OFF
cmake --build "${build_dir}" --target zlang_driver zlang_verify_driver --parallel \
    "${ZLANG_JOBS:-$(nproc 2>/dev/null || printf '4')}"

install -m 755 "${build_dir}/tools/zc/zlang" "${stage}/bin/zlang"
install -m 755 "${build_dir}/tools/zlang_verify/zlang_verify" "${stage}/bin/zlang_verify"
cp -R "${root}/include/zlang" "${stage}/include/zlang"
mkdir -p "${stage}/include/zlang/version"
cp "${build_dir}/generated/include/zlang/version/version.h" "${stage}/include/zlang/version/"
cp "${build_dir}/generated/include/zlang/version/version_config.h" "${stage}/include/zlang/version/"

tar -czf "${stage}/starter.tar.gz" -C "${root}" \
    --exclude='starter/bin/app' \
    --exclude='starter/bin/*.exe' \
    --exclude='starter/cmake-build*' \
    starter
install -m 755 "${root}/scripts/install.sh" "${stage}/install.sh"
cat > "${stage}/README.md" <<EOF
# zlang ${version}

This bundle contains the universal driver, the public headers and a starter project archive.

\`\`\`sh
./install.sh --prefix /path/to/prefix
\`\`\`

The installer writes \`bin/zlang\`, \`include/zlang\` and \`share/zlang/starter.tar.gz\` under the
selected prefix.
EOF

printf 'Release bundle written to %s\n' "${stage}"
