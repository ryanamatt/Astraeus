#!/usr/bin/env bash
#
# tools/qmllint.sh - run qmllint over QML sources (.qml)
#
# Usage:
#   tools/qmllint.sh [--check] [path ...]
#
#   (no args)    lint every .qml under qml/
#   path ...     one or more files and/or directories. Directories are
#                searched recursively (sub-directories included) for
#                .qml files. Duplicates are linted once.
#   --check      treat any warning as an error and exit 1 (for CI/hooks)
#   -h, --help   show this help
#
# Examples:
#   tools/qmllint.sh qml/Bar.qml qml/Clock.qml
#   tools/qmllint.sh --check qml
#
# Directory searches skip third_party/ and the build directory.
# Severities come from .qmllint.ini in the repo root. The build directory
# is added to the QML import path so the Astraeus module resolves, so run
# `just build` first.
#
# Anything under qml/ is linted from a staging copy in
# <BUILD_DIR>/qmllint-stage, which holds a generated qmldir that declares
# singletons (the qmldir CMake generates next to the copied sources does
# not). Reported paths therefore point into the staging directory; edit the
# files in qml/, not the copies. The staging directory is rebuilt each run.
#
# Environment:
#   BUILD_DIR    build directory (default: build)

set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."

BUILD_DIR="${BUILD_DIR:-build}"
STAGE_DIR="${BUILD_DIR}/qmllint-stage"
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
QMLLINT=""
for candidate in qmllint qmllint6 qmllint-qt6 /usr/lib/qt6/bin/qmllint; do
    if command -v "${candidate}" >/dev/null 2>&1; then
        QMLLINT="${candidate}"
        break
    fi
done
if [[ -z "${QMLLINT}" ]]; then
    echo "qmllint not found. Install it: sudo pacman -S qt6-declarative" >&2
    exit 1
fi

if [[ ! -d "${BUILD_DIR}" ]]; then
    echo "${BUILD_DIR}/ not found. Run: just build" >&2
    exit 1
fi

if [[ ${#paths[@]} -eq 0 ]]; then
    if [[ ! -d qml ]]; then
        echo "Error: 'qml' directory not found." >&2
        exit 1
    fi
    paths=(qml)
fi

# Write a qmldir into $1 that lists every .qml file there, marking files
# that use "pragma Singleton" as singletons.
write_qmldir() {
    local dir="$1" f name
    : > "${dir}/qmldir"
    for f in "${dir}"/*.qml; do
        [[ -e "${f}" ]] || continue
        name="$(basename "${f}" .qml)"
        [[ "${name}" =~ ^[A-Z] ]] || continue
        if grep -q '^[[:space:]]*pragma[[:space:]]\+Singleton' "${f}"; then
            printf 'singleton %s 1.0 %s.qml\n' "${name}" "${name}" >> "${dir}/qmldir"
        else
            printf '%s 1.0 %s.qml\n' "${name}" "${name}" >> "${dir}/qmldir"
        fi
    done
}

# Rebuild the staging copy of qml/ with a generated qmldir in every directory.
if [[ -d qml ]]; then
    rm -rf "${STAGE_DIR}"
    mkdir -p "${STAGE_DIR}"
    cp -r qml/. "${STAGE_DIR}/"
    while IFS= read -r -d '' d; do
        write_qmldir "${d}"
    done < <(find "${STAGE_DIR}" -type d -print0)
fi

# Map a path under qml/ to its staging copy; leave other paths alone.
to_stage_path() {
    case "$1" in
        qml|qml/)  printf '%s\n' "${STAGE_DIR}" ;;
        qml/*)     printf '%s\n' "${STAGE_DIR}/${1#qml/}" ;;
        *)         printf '%s\n' "$1" ;;
    esac
}

# Expand the given paths into a de-duplicated list of .qml files.
build_name="$(basename "${BUILD_DIR}")"
declare -A seen=()
files=()

add_file() {
    local key
    key="$(realpath -- "$1")"
    if [[ -z "${seen[${key}]:-}" ]]; then
        seen["${key}"]=1
        files+=("${key}")
    fi
}

for p in "${paths[@]}"; do
    p="$(to_stage_path "${p}")"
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

args=(-I "$(realpath "${BUILD_DIR}")")
if [[ "${CHECK}" -eq 1 ]]; then
    # qmllint exits 0 on plain warnings; this makes them fail the run.
    args+=(--max-warnings 0)
fi

echo "Running qmllint on ${#files[@]} file(s)..."
"${QMLLINT}" "${args[@]}" "${files[@]}"
echo "Lint complete."

