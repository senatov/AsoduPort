#!/bin/zsh
# Stamp AsoduPort release version files under gui/resources/.
#
# Usage: RELEASE_VERSION=<four-component> RELEASE_BUILD=<integer> \
#          zsh Scripts/refreshVersionFile.zsh
#
# Writes:
#   gui/resources/release_version.asc  four-component RELEASE version (seed)
#   gui/resources/release_build.asc    monotonic build number (seed floor)
#   gui/resources/curr_version.asc     human-readable version/build/date stamp
#   gui/resources/release_date.asc     release date YYYY.MM.DD
#
# The Cargo workspace version intentionally stays three-component SemVer; the
# four-component RELEASE version is stored only in these files and in git tags.
# Scripts/release.zsh backs up these files before stamping and restores them
# on failure, so a failed release never leaves half-written state behind.
set -euo pipefail

SCRIPT_DIR="${0:A:h}"
PROJECT_DIR="${ASODU_PROJECT_DIR:-${SCRIPT_DIR:h}}"
TARGET_DIR="${PROJECT_DIR}/gui/resources"

RELEASE_VERSION="${RELEASE_VERSION:-${ASODU_RELEASE_VERSION:-}}"
RELEASE_BUILD="${RELEASE_BUILD:-${ASODU_RELEASE_BUILD:-}}"

if [[ -z "${RELEASE_VERSION}" || -z "${RELEASE_BUILD}" ]]; then
    print -u2 "RELEASE_VERSION and RELEASE_BUILD must be set (four-component version and integer build)."
    exit 1
fi
RELEASE_VERSION="${RELEASE_VERSION#v}"
if [[ ! "${RELEASE_VERSION}" =~ '^[0-9]+\.[0-9]\.[0-9]\.[0-9]$' ]]; then
    print -u2 "Invalid RELEASE_VERSION '${RELEASE_VERSION}'. Expected four components, e.g. 0.1.0.1."
    exit 1
fi
if [[ "${RELEASE_BUILD}" != <-> ]]; then
    print -u2 "Invalid RELEASE_BUILD '${RELEASE_BUILD}'. Expected a non-negative integer."
    exit 1
fi

NOW="$(date +'%Y.%m.%d %H:%M:%S')"
RELEASE_DATE="$(date +'%Y.%m.%d')"
VERSION_STRING="${RELEASE_VERSION} (build ${RELEASE_BUILD}) — ${NOW}"

mkdir -p "${TARGET_DIR}"

print -r -- "${RELEASE_VERSION}" > "${TARGET_DIR}/release_version.asc"
print -r -- "${RELEASE_BUILD}" > "${TARGET_DIR}/release_build.asc"
print -r -- "${VERSION_STRING}" > "${TARGET_DIR}/curr_version.asc"
print -r -- "${RELEASE_DATE}" > "${TARGET_DIR}/release_date.asc"

for file in release_version.asc release_build.asc curr_version.asc release_date.asc; do
    if [[ ! -s "${TARGET_DIR}/${file}" ]]; then
        print -u2 "ERROR: ${TARGET_DIR}/${file} is empty after write."
        exit 2
    fi
done

print "Stamped ${VERSION_STRING}"
