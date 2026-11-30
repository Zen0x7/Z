#!/bin/sh
# Install a zlang release bundle: driver, public headers and starter archive.
set -eu

usage() {
    printf 'usage: install.sh [--prefix DIR] [--destdir DIR]\n' >&2
}

prefix='/usr/local'
destdir=''
while [ "$#" -gt 0 ]; do
    case "$1" in
        --prefix)
            shift
            if [ "$#" -eq 0 ]; then
                usage
                exit 1
            fi
            prefix=$1
            ;;
        --destdir)
            shift
            if [ "$#" -eq 0 ]; then
                usage
                exit 1
            fi
            destdir=$1
            ;;
        --help|-h)
            usage
            exit 0
            ;;
        *)
            usage
            exit 1
            ;;
    esac
    shift
done

package_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
for _asset in bin/zlang bin/zlang_verify include/zlang/zlang.h \
    lib/cmake/zlang/zlangConfig.cmake share/zlang/starter.tar.gz; do
    if [ ! -e "${package_dir}/${_asset}" ]; then
        printf 'error: release bundle is incomplete: missing %s\n' "${_asset}" >&2
        exit 1
    fi
done

target="${destdir}${prefix}"
mkdir -p "${target}/bin" "${target}/include" "${target}/lib/cmake" "${target}/share/zlang"
install -m 755 "${package_dir}/bin/zlang" "${target}/bin/zlang"
install -m 755 "${package_dir}/bin/zlang_verify" "${target}/bin/zlang_verify"
rm -rf "${target}/include/zlang" "${target}/lib/cmake/zlang"
cp -R "${package_dir}/include/zlang" "${target}/include/zlang"
cp -R "${package_dir}/lib/cmake/zlang" "${target}/lib/cmake/zlang"
install -m 644 "${package_dir}/share/zlang/starter.tar.gz" "${target}/share/zlang/starter.tar.gz"

printf 'Installed zlang to %s\n' "${target}"
