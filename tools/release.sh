#!/usr/bin/env bash
#
# tools/release.sh - check, tag and push an Astraeus release
#
# Usage:
#   tools/release.sh [--dry-run] <version>
#
# Options:
#   -n, --dry-run    run every check, but do not tag or push
#   -h, --help       show this help
#
# Examples:
#   tools/release.sh --dry-run 0.1.0
#   tools/release.sh 0.1.0
#
# Needs a "## 0.1.0" style heading for the version in CHANGELOG.md.
#
# Environment:
#   RELEASE_BRANCH   branch to release from (default: master)

set -euo pipefail

cd "$(dirname ${BASH_SOURCE[0]})/.."

RELEASE_BRANCH="${RELEASE_BRANCH:-master}"
BUILD_DIR="build-release"
DRY_RUN=0
VERSION=""

usage() {
    awk 'NR >= 3 { if (/^#/) print; else exit }' "${BASH_SOURCE[0]}" \
        | sed 's/^# \{0,1\}//'
}

die() { echo "Error: $*" >&2; exit 1; }

while [[ $# -gt 0 ]]; do
    case "$1" in
        -n | --dry-run) DRY_RUN=1 ;;
        -h | --help)    usage; exit 0 ;;
        -*)             echo "Unknown option: $1" >&2; usage >&2; exit 1 ;;
        *)              [[ -z "${VERSION}" ]] || die "only one version allowed"
                        VERSION="$1" ;;
    esac
    shift
done

[[ -n "${VERSION}" ]] || { usage >&2; exit 1; }
[[ "${VERSION}" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || die "version must look like 0.1.0"

[[ -n "${VERSION}" ]] || { usage >&2; exit 1; }
[[ "${VERSION}" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || die "version must look like 0.1.0"
TAG="v${VERSION}"

[[ "$(git branch --show-current)" == "${RELEASE_BRANCH}" ]] \
    || die "switch to ${RELEASE_BRANCH} first"
[[ -z "$(git status --porcelain)" ]] || die "working tree is not clean"
git fetch --quiet --tags origin "${RELEASE_BRANCH}"
[[ "$(git rev-parse HEAD)" == "$(git rev-parse FETCH_HEAD)" ]] \
    || die "${RELEASE_BRANCH} is not in sync with origin"
if git rev-parse -q --verify "refs/tags/${TAG}" >/dev/null; then
    die "tag ${TAG} already exists"
fi
grep -qE "^## \[?v?${VERSION//./\\.}([] ]|$)" CHANGELOG.md 2>/dev/null \
    || die "CHANGELOG.md has no '## ${VERSION}' heading"

rm -rf "${BUILD_DIR}"
cmake -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build "${BUILD_DIR}" --parallel "$(nproc)"
QT_QPA_PLATFORM=offscreen ctest --test-dir "${BUILD_DIR}" --output-on-failure
BUILD_DIR="${BUILD_DIR}" tools/lint.sh --check

if [[ "${DRY_RUN}" -eq 1 ]]; then
    echo "Dry run passed. ${TAG} was not created."
    exit 0
fi

read -r -p "Tag and push ${TAG}? [y/N] " answer
[[ "${answer}" == [yY] ]] || die "aborted"

git tag -a "${TAG}" -m "Astraeus ${VERSION}"
git push origin "${TAG}"
echo "Released ${TAG}. Next: update astraeus-packaging."

