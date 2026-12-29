#!/bin/zsh
# Print the next four-component AsoduPort release version, carrying each digit at 9.
#
# Usage: zsh Scripts/next_release_version.zsh [current-version]
#
# With no argument the current version is taken from the latest git tag
# matching v[0-9]* (highest version wins); when no such tag exists the seed
# file gui/resources/release_version.asc is used instead. An explicit argument
# (with or without a leading "v") overrides both.
#
# Version shape: <major>.<d>.<d>.<d> where major is one or more digits and the
# last three components are single digits 0-9. Incrementing carries at 9:
#   0.1.0.0 -> 0.1.0.1   0.1.0.9 -> 0.1.1.0   0.1.9.9 -> 0.2.0.0
#   0.9.9.9 -> 1.0.0.0   9.9.9.9 -> 10.0.0.0
# A three-component input (e.g. tag v0.1.0) is normalized to four components
# by appending .0 before incrementing. The Cargo workspace version stays
# three-component SemVer; this four-component RELEASE version lives only in
# gui/resources/release_version.asc and the release tags.
set -euo pipefail

PROJECT_DIR="${ASODU_PROJECT_DIR:-${0:A:h:h}}"
VERSION_FILE="${ASODU_RELEASE_VERSION_FILE:-${PROJECT_DIR}/gui/resources/release_version.asc}"

current="${1:-}"
if [[ -z "${current}" ]]; then
    tag="$(git -C "${PROJECT_DIR}" tag -l 'v[0-9]*' --sort=-v:refname 2>/dev/null | head -1)"
    if [[ -n "${tag}" ]]; then
        current="${tag}"
    elif [[ -f "${VERSION_FILE}" ]]; then
        current="$(<"${VERSION_FILE}")"
    else
        print -u2 "No v[0-9]* tag found and seed file missing: ${VERSION_FILE}"
        exit 1
    fi
fi

current="${current#v}"
# Normalize a three-component version to four components.
if [[ "${current}" =~ '^[0-9]+\.[0-9]\.[0-9]$' ]]; then
    current="${current}.0"
fi
if [[ ! "${current}" =~ '^[0-9]+\.[0-9]\.[0-9]\.[0-9]$' ]]; then
    print -u2 "Expected a four-component release version (last three components are single digits 0-9): ${current}"
    exit 1
fi

parts=("${(@s:.:)current}")
for index in 4 3 2; do
    if (( parts[index] < 9 )); then
        (( parts[index] += 1 ))
        for lower in {4..2}; do
            if (( lower > index )); then parts[lower]=0; fi
        done
        print "${(j:.:)parts}"
        exit 0
    fi
done
(( parts[1] += 1 ))
print "${parts[1]}.0.0.0"
