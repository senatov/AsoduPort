#!/bin/zsh
# MARK: - Verify the staged AsoduPort.app release bundle.
# Usage: zsh Scripts/verify_release_bundle.zsh <app-path> <version> [build]
# Set ASODU_SOURCE_DIR to also reject any runtime reference back to the source
# checkout (the app bundle must be self-contained).
set -euo pipefail

fail() {
    print -u2 "❌ Release bundle check: $1"
    exit 1
}

if (( $# < 2 || $# > 3 )); then
    fail "usage: zsh Scripts/verify_release_bundle.zsh <app-path> <version> [build]"
fi

app="$1"
version="$2"
build="${3:-}"
app_name="${ASODU_APP_NAME:-AsoduPort}"
binary_name="${ASODU_BINARY_NAME:-asodu-gpui}"
plist="${app}/Contents/Info.plist"
launcher="${app}/Contents/MacOS/${app_name}"
binary="${app}/Contents/MacOS/${binary_name}"
resources="${app}/Contents/Resources"

[[ "${version}" =~ '^[0-9]+\.[0-9]\.[0-9]\.[0-9]$' ]] || fail "invalid four-component version: ${version}"
[[ -f "${plist}" ]] || fail "missing Info.plist: ${plist}"
plutil -lint "${plist}" >/dev/null || fail "Info.plist does not lint: ${plist}"
[[ -x "${launcher}" ]] || fail "missing or non-executable launcher: ${launcher}"
[[ -x "${binary}" ]] || fail "missing or non-executable binary: ${binary}"
file "${binary}" | grep 'Mach-O' >/dev/null || fail "binary is not a Mach-O executable: ${binary}"

grep -q 'ASODU_DATA_DIR' "${launcher}" || fail "launcher does not set ASODU_DATA_DIR"
grep -q 'ASODU_DB' "${launcher}" || fail "launcher does not set ASODU_DB"
grep -q 'Application Support' "${launcher}" || fail "launcher does not place the user DB in Application Support"
grep -q 'mkdir -p' "${launcher}" || fail "launcher does not create the user DB directory on first launch"
grep -q 'Resources/data/asodu.db\|resources/data/asodu.db' "${launcher}" || fail "launcher does not seed the user DB from the bundled data/asodu.db"

bundle_version="$(/usr/bin/plutil -extract CFBundleShortVersionString raw -o - "${plist}" 2>/dev/null)" || fail "missing CFBundleShortVersionString"
[[ "${bundle_version}" == "${version}" ]] || fail "app version ${bundle_version} differs from release ${version}"

if [[ -n "${build}" ]]; then
    bundle_build="$(/usr/bin/plutil -extract CFBundleVersion raw -o - "${plist}" 2>/dev/null)" || fail "missing CFBundleVersion"
    [[ "${bundle_build}" == "${build}" ]] || fail "app build ${bundle_build} differs from reserved build ${build}"
    [[ "$(cat "${resources}/release_build.asc" 2>/dev/null)" == "${build}" ]] || fail "stamped release_build.asc differs from build ${build}"
fi
[[ "$(cat "${resources}/release_version.asc" 2>/dev/null)" == "${version}" ]] || fail "stamped release_version.asc differs from version ${version}"

declared_minimum="$(/usr/bin/plutil -extract LSMinimumSystemVersion raw -o - "${plist}" 2>/dev/null)" || fail "missing LSMinimumSystemVersion"

# Canonical data must be staged as copies inside the bundle.
[[ -s "${resources}/data/asodu.db" ]] || fail "missing staged data/asodu.db"
[[ -s "${resources}/data/animations.json" ]] || fail "missing staged data/animations.json"
slide_count=$(find "${resources}/data/slides" -name '*.json' 2>/dev/null | wc -l | tr -d ' ')
[[ "${slide_count}" -eq 5 ]] || fail "expected exactly five staged slides, found ${slide_count}"
for name in mel_01.json mel_02.json mel_03.json mel_04.json mel_05.json; do
    slide="${resources}/data/slides/${name}"
    [[ -f "${slide}" && -s "${slide}" ]] || fail "missing or empty staged slide: ${name}"
    grep -Eq '"format"[[:space:]]*:[[:space:]]*"asodu-vector-1"' "${slide}" || \
        fail "invalid asodu-vector-1 format in ${name}"
    if [[ -n "${ASODU_SOURCE_DIR:-}" ]]; then
        source_slide="${ASODU_SOURCE_DIR}/data/slides/${name}"
        [[ -f "${source_slide}" && -s "${source_slide}" ]] || fail "missing source slide: ${name}"
        cmp -s "${source_slide}" "${slide}" || fail "staged slide differs from source: ${name}"
    fi
done
grep -Eq '"format"[[:space:]]*:[[:space:]]*"asodu-animations-1"' "${resources}/data/animations.json" || \
    fail "invalid asodu-animations-1 format"
if [[ -n "${ASODU_SOURCE_DIR:-}" ]]; then
    cmp -s "${ASODU_SOURCE_DIR}/data/animations.json" "${resources}/data/animations.json" || \
        fail "staged animations.json differs from source"
fi

# The bundle must not depend on the source checkout at runtime.
if [[ -n "${ASODU_SOURCE_DIR:-}" ]]; then
    if grep -rF "${ASODU_SOURCE_DIR}" "${plist}" "${launcher}" >/dev/null 2>&1; then
        fail "bundle files reference the source checkout ${ASODU_SOURCE_DIR}"
    fi
    if otool -L "${binary}" 2>/dev/null | grep -F "${ASODU_SOURCE_DIR}" >/dev/null; then
        fail "binary links against the source checkout ${ASODU_SOURCE_DIR}"
    fi
fi

print "   Release bundle OK: version ${bundle_version}, build ${bundle_build:-?}, minimum macOS ${declared_minimum}, ${slide_count} slide(s) staged"
