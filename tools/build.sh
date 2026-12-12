#!/usr/bin/env bash
#
# tools/build.sh - configure and build Astraeus (astra) for development
#
# Usage:
#   tools/build.sh [options]
#
# Options:
#   -c, --clean      wipe the build directory first
#   -r, --release    Release build (default: Debug)
#   -h, --help       show this help
#
# Environment:
#   BUILD_DIR        build directory (default: build)
#   BUILD_TYPE       Debug or Release (overridden by --release)

set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."

BUILD_DIR="${BUILD_DIR:-build}"
BUILD_TYPE="${BUILD_TYPE:-Debug}"
JOBS="$(nproc)"
CLEAN=0

usage() { sed -n '3,15p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; }

while [[ $# -gt 0 ]]; do
    case "$1" in
        -c|--clean)   CLEAN=1 ;;
        -r|--release) BUILD_TYPE=Release ;;
        -h|--help)    usage; exit 0 ;;
        -*)           echo "Unknown option: $1" >&2; usage >&2; exit 1 ;;
        *)            echo "Unexpected argument: $1" >&2; usage >&2; exit 1 ;;
    esac
    shift
done

if ! command -v cmake >/dev/null 2>&1; then
    echo "cmake not found. Install it: sudo pacman -S cmake base-devel" >&2
    exit 1
fi

if [[ "${CLEAN}" -eq 1 ]]; then
    rm -rf "${BUILD_DIR}"
fi

cmake -B "${BUILD_DIR}" \
    -DCMAKE_BUILD_TYPE="${BUILD_TYPE}"

echo "Building astra (${BUILD_TYPE})"
cmake --build "${BUILD_DIR}" --parallel "${JOBS}"

