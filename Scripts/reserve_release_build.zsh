#!/bin/zsh
# Reserve the next AsoduPort release build number.
#
# Usage: zsh Scripts/reserve_release_build.zsh [project-dir]
#
# The monotonic counter lives in the git common directory (asodu-release-build)
# so it survives version-stamp restores and is shared across linked worktrees.
# gui/resources/release_build.asc is the tracked seed floor: a fresh clone (or
# a deleted counter) can never reuse a build number at or below the seed.
# ASODU_RELEASE_BUILD (or legacy RELEASE_BUILD) is an explicit floor: a higher
# requested value wins, a lower one is ignored. The counter never moves
# backward. Access is serialized with zsystem flock.
set -euo pipefail
zmodload zsh/system

PROJECT_DIR="${1:-${ASODU_PROJECT_DIR:-${0:A:h:h}}}"
SEED_FILE="${ASODU_RELEASE_BUILD_FILE:-${PROJECT_DIR}/gui/resources/release_build.asc}"

if common_dir="$(git -C "${PROJECT_DIR}" rev-parse --path-format=absolute --git-common-dir 2>/dev/null)"; then
    :
else
    common_dir="$(git -C "${PROJECT_DIR}" rev-parse --git-common-dir)"
    [[ "${common_dir}" = /* ]] || common_dir="${PROJECT_DIR}/${common_dir}"
fi
counter="${common_dir}/asodu-release-build"

touch "${counter}.lock"
zsystem flock -t 10 "${counter}.lock"

last=0
if [[ -f "${counter}" ]]; then
    last="$(<"${counter}")"
fi

seed=0
if [[ -f "${SEED_FILE}" ]]; then
    seed="$(<"${SEED_FILE}")"
fi

requested="${ASODU_RELEASE_BUILD:-${RELEASE_BUILD:-0}}"

if [[ "${last}" != <-> || "${seed}" != <-> || "${requested}" != <-> ]]; then
    print -u2 "Invalid release build counter, seed file, or ASODU_RELEASE_BUILD (integers expected)"
    print -u2 "  counter=${last} seed=${seed} requested=${requested}"
    exit 1
fi

# A manually requested higher build is a floor. Never reuse an earlier number.
next=$(( (last > seed ? last : seed) + 1 ))
if (( requested > next )); then
    next=${requested}
fi
print -r -- "${next}" > "${counter}.tmp"
mv -f "${counter}.tmp" "${counter}"
print -r -- "${next}"
