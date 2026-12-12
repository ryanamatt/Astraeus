#!/usr/bin/env bash
#
# tools/qmlformat.sh - run qmlformat over QML sources (.qml)
#
# Usage:
#   tools/qmlformat.sh [--check] [path ...]
#
#   (no args)    format every .qml under qml/ in place
#   path ...     one or more files and/or directories. Directories are
#                searched recursively for .qml files. Duplicates are
#                processed once.
#   --check      report problems, change nothing, exit 1 if any
#   -h, --help   show this help
#
# Examples:
#   tools/qmlformat.sh
#   tools/qmlformat.sh qml/Bar.qml
#   tools/qmlformat.sh --check qml
#
# Directory searches skip third_party/ and the build directory.
# Style comes from .qmlformat.ini in the repo root.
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

# Distros name the binary differently; Qt's own bin dir is not always on PATH.
QMLFORMAT=""
for candidate in qmlformat qmlformat6 qmlformat-qt6 /usr/lib/qt6/bin/qmlformat; do
    if command -v "${candidate}" >/dev/null 2>&1; then
        QMLFORMAT="${candidate}"
        break
    fi
done
if [[ -z "${QMLFORMAT}" ]]; then
    echo "qmlformat not found. Install it: sudo pacman -S qt6-declarative" >&2
    exit 1
fi

if [[ ${#paths[@]} -eq 0 ]]; then
    if [[ ! -d qml ]]; then
        echo "Error: 'qml' directory not found." >&2
        exit 1
    fi
    paths=(qml)
fi

# Expand the given paths into a de-duplicated list of .qml files.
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
                -type f -name '*.qml' -print0 | sort -z
        )
    elif [[ -f "${p}" ]]; then
        if [[ "${p}" != *.qml ]]; then
            echo "Not a .qml file: ${p}" >&2
            exit 1
        fi
        add_file "${p}"
    else
        echo "File or directory not found: ${p}" >&2
        exit 1
    fi
done

if [[ ${#files[@]} -eq 0 ]]; then
    echo "No .qml files found in: ${paths[*]}" >&2
    exit 1
fi

if [[ "${CHECK}" -eq 1 ]]; then
    echo "Checking QML formatting on ${#files[@]} file(s)..."
    bad=0
    for f in "${files[@]}"; do
        # qmlformat prints the formatted result to stdout when not given -i.
        if ! "${QMLFORMAT}" "${f}" | diff -u --label "${f}" --label "${f} (formatted)" "${f}" -; then
            bad=$((bad + 1))
        fi
    done
    if [[ "${bad}" -gt 0 ]]; then
        echo "${bad} file(s) need formatting. Run: just qml-format" >&2
        exit 1
    fi
    echo "Formatting OK."
else
    echo "Running qmlformat on ${#files[@]} file(s)..."
    "${QMLFORMAT}" -i "${files[@]}"
    echo "Formatting complete."
fi
