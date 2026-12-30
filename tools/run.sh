#!/usr/bin/env bash
#
# tools/run.sh - run Astraeus from the build tree
#
# Usage:
#   tools/run.sh                 same as: astra run
#   tools/run.sh <astra args>    any astra command or option, e.g.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${ROOT}"

if [[ ! -x build/astra ]]; then
    echo "build/astra not found. Build first: just build" >&2
    exit 1
fi

echo "+ ./build/astra $*"
exec env ASTRA_LOG_LEVEL=debug ./build/astra "$@"
