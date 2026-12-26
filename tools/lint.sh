#!/usr/bin/env bash
#
# tools/lint.sh - run clang-tidy over C++ sources (.cpp and .hpp)
#
# Usage:
#   tools/lint.sh [--check] [path ...]
#
#   (no args)    lint every .cpp and .hpp under src/
#   path ...     one or more files and/or directories. Directories are
#                searched recursively (sub-directories included) for
#                .cpp and .hpp files. Duplicates are linted once.
#   --check      treat any warning as an error and exit 1 (for CI/hooks)
#   -h, --help   show this help
#
# Examples:
#   tools/lint.sh <file1> <file2>
#   tools/lint.sh <file1>
#   tools/lint.sh --check <dir> <file>

# Directory searches skip third_party/ and the build directory.
# Needs build/compile_commands.json, so run `just build` first.
#
# Environment:
#   BUILD_DIR    build directory (default: build)

set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."

BUILD_DIR="${BUILD_DIR:-build}"
CHECK=0
paths=()

# Print the leading comment block (from line 3 on) as help text.
usage() {
    awk 'NR >= 3 { if (/^#/) print; else exit }' "${BASH_SOURCE[0]}" \
        | sed 's/^# \{0,1\}//'
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --check)   CHECK=1 ;;
        -h|--help) usage; exit 0 ;;
        --)        shift; paths+=("$@"); break ;;
        -*)        echo "Unknown option: $1" >&2; usage >&2; exit 1 ;;
        *)         paths+=("$1") ;;
    esac
    shift
done

if ! command -v clang-tidy >/dev/null 2>&1; then
    echo "clang-tidy not found. Install it: sudo pacman -S clang" >&2
    exit 1
fi

if [[ ! -f "${BUILD_DIR}/compile_commands.json" ]]; then
    echo "${BUILD_DIR}/compile_commands.json not found. Run: just build" >&2
    exit 1
fi

if [[ ${#paths[@]} -eq 0 ]]; then
    if [[ ! -d src ]]; then
        echo "Error: 'src' directory not found." >&2
        exit 1
    fi
    paths=(src tests)
fi

# Expand the given paths into a de-duplicated list of .cpp/.hpp files.
build_name="$(basename "${BUILD_DIR}")"
declare -A seen=()
files=()

add_file() {
    local key
    key="$(realpath -- "$1")"
    if [[ -z "${seen[${key}]:-}" ]]; then
        seen["${key}"]=1
        files+=("$1")
    fi
}

for p in "${paths[@]}"; do
    if [[ -d "${p}" ]]; then
        while IFS= read -r -d '' f; do
            add_file "${f}"
        done < <(
            find "${p}" \( -name third_party -o -name "${build_name}" \) -prune -o \
                -type f \( -name '*.cpp' -o -name '*.hpp' \) -print0 | sort -z
        )
    elif [[ -f "${p}" ]]; then
        if [[ "${p}" != *.cpp && "${p}" != *.hpp ]]; then
            echo "Not a .cpp or .hpp file: ${p}" >&2
            exit 1
        fi
        add_file "${p}"
    else
        echo "File or directory not found: ${p}" >&2
        exit 1
    fi
done

if [[ ${#files[@]} -eq 0 ]]; then
    echo "No .cpp or .hpp files found in: ${paths[*]}" >&2
    exit 1
fi

# GCC-built compile databases can carry flags clang does not know
# (e.g. Qt on Arch adds -mno-direct-extern-access). Lint against a
# filtered copy so the real build directory is left untouched.
#
# Headers are not in the database themselves. clang-tidy infers their
# flags from the closest matching entry, so they can be linted directly.
tidy_db="$(mktemp -d)"
trap 'rm -rf "${tidy_db}"' EXIT
sed 's/ -mno-direct-extern-access//g' \
    "${BUILD_DIR}/compile_commands.json" > "${tidy_db}/compile_commands.json"

# Match src/ whether clang-tidy reports headers as relative or absolute paths.
root_re="$(pwd -P | sed 's#[][\.*^$+?(){}|]#\\&#g')"
header_filter="^(${root_re}/)?src/.*"

args=(--header-filter="${header_filter}" --exclude-header-filter='third_party/.*' -p "${tidy_db}" --quiet)
if [[ "${CHECK}" -eq 1 ]]; then
    # clang-tidy exits 0 on plain warnings; this makes them fail the run.
    args+=(--warnings-as-errors='*')
fi

jobs+="${JOBS:-$(( $(nproc) / 2 ))}"
echo "Running clang-tidy on ${#files[@]} file(s) with ${jobs} job(s)..."
printf '%s\0' "${files[@]}" | xargs -0 -P "${jobs}" -n 1 clang-tidy "${args[@]}"
echo "Lint complete."

