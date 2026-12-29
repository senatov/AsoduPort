#!/usr/bin/env zsh
# Build, sign, tag, and publish an AsoduPort DMG to GitHub in one command.
#
# Usage: zsh Scripts/publish_release.zsh [version] [--notarize]
#
# When ASODU_SIGN_IDENTITY is unset, exactly one Developer ID Application
# identity must be available in the macOS keychain. Its team ID is extracted
# from the identity name. Ambiguous or missing identities fail before building;
# set ASODU_SIGN_IDENTITY and ASODU_TEAM_ID explicitly to override detection.
# Notarization is never implied: --notarize still requires its own credentials.
set -euo pipefail

SCRIPT_DIR="${0:A:h}"
PROJECT_DIR="${SCRIPT_DIR:h}"
cd "${PROJECT_DIR}"

fail() {
    print -u2 "❌ $*"
    exit 1
}

if [[ -z "${ASODU_SIGN_IDENTITY:-}" ]]; then
    command -v security >/dev/null 2>&1 || \
        fail "macOS security tool not found; set ASODU_SIGN_IDENTITY and ASODU_TEAM_ID explicitly."
    identity_output="$(security find-identity -v -p codesigning 2>/dev/null | \
        grep 'Developer ID Application:' || true)"
    identity_count=0
    if [[ -n "${identity_output}" ]]; then
        identity_count="$(print -r -- "${identity_output}" | wc -l | tr -d ' ')"
    fi
    (( identity_count == 1 )) || \
        fail "Expected exactly one Developer ID Application identity, found ${identity_count}. Set ASODU_SIGN_IDENTITY and ASODU_TEAM_ID explicitly."
    identity_line="$(print -r -- "${identity_output}" | head -1)"
    ASODU_SIGN_IDENTITY="$(print -r -- "${identity_line}" | \
        sed -E 's/^.*"([^"]+)"[[:space:]]*$/\1/')"
    [[ "${ASODU_SIGN_IDENTITY}" == Developer\ ID\ Application:* ]] || \
        fail "Could not parse the Developer ID identity name; set ASODU_SIGN_IDENTITY explicitly."
    export ASODU_SIGN_IDENTITY
    print "   Auto-selected signing identity: ${ASODU_SIGN_IDENTITY}"
fi

if [[ -z "${ASODU_TEAM_ID:-}" ]]; then
    if [[ "${ASODU_SIGN_IDENTITY}" =~ '\(([A-Z0-9]{10})\)$' ]]; then
        ASODU_TEAM_ID="${match[1]}"
        export ASODU_TEAM_ID
        print "   Auto-detected team ID: ${ASODU_TEAM_ID}"
    else
        fail "Could not extract a team ID from '${ASODU_SIGN_IDENTITY}'. Set ASODU_TEAM_ID explicitly."
    fi
fi

exec zsh "${SCRIPT_DIR}/release.zsh" --publish "$@"
