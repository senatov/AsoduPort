#!/usr/bin/env zsh
# Temporary-fixture tests for the AsoduPort release automation scripts.
#
# Creates a throwaway git repository under /tmp, copies the version/build
# scripts and seed files into it, and verifies:
#   - four-component version carry (each digit carries at 9)
#   - default version selection (seed file without tags, latest v[0-9]* tag
#     with tags) and self-increment after stamping
#   - build-number monotonicity (counter in the git common dir, seed floor,
#     explicit ASODU_RELEASE_BUILD/RELEASE_BUILD floor, restore safety,
#     concurrent reserves)
#   - version stamp validation
#
# The real checkout, its git common directory, and the canonical data files
# are never touched. Usage: zsh Scripts/test_release_automation.zsh
set -euo pipefail

SCRIPT_DIR="${0:A:h}"
checks=0

fail() { print -u2 "❌ FAIL: $*"; exit 1 }
ok() { (( checks += 1 )); print "ok ${checks} - $1" }
assert_eq() {
    local got="$1" want="$2" what="$3"
    [[ "${got}" == "${want}" ]] || fail "${what}: expected '${want}', got '${got}'"
    ok "${what}"
}
assert_fails() {
    local what="$1"; shift
    if "$@" >/dev/null 2>&1; then
        fail "${what}: expected a non-zero exit, got success"
    fi
    ok "${what}"
}

root="$(mktemp -d /tmp/asodu_release_test.XXXXXX)"
trap 'rm -rf "${root}"' EXIT

# ── Fixture: throwaway project with its own git repo ────────────────────────
git init -q "${root}"
mkdir -p "${root}/Scripts" "${root}/gui/resources"
cp "${SCRIPT_DIR}/next_release_version.zsh" \
   "${SCRIPT_DIR}/reserve_release_build.zsh" \
   "${SCRIPT_DIR}/refreshVersionFile.zsh" \
   "${SCRIPT_DIR}/stamp_version.zsh" \
   "${SCRIPT_DIR}/generate_launcher.zsh" \
   "${root}/Scripts/"
print '0.1.0.0' > "${root}/gui/resources/release_version.asc"
print '0' > "${root}/gui/resources/release_build.asc"
git -C "${root}" -c user.email=test@example.com -c user.name=test commit -q --allow-empty -m fixture

nv() { zsh "${root}/Scripts/next_release_version.zsh" "$@"; }
rb() { zsh "${root}/Scripts/reserve_release_build.zsh" "${root}"; }
rb_env() { env "$@" zsh "${root}/Scripts/reserve_release_build.zsh" "${root}"; }
stamp() { env "$@" zsh "${root}/Scripts/stamp_version.zsh"; }
counter_file="$(git -C "${root}" rev-parse --path-format=absolute --git-common-dir)/asodu-release-build"

print "# version carry"
assert_eq "$(nv 0.1.0.0)" "0.1.0.1" "0.1.0.0 increments the last digit"
assert_eq "$(nv 0.1.0.9)" "0.1.1.0" "0.1.0.9 carries into the third component"
assert_eq "$(nv 0.1.9.9)" "0.2.0.0" "0.1.9.9 carries into the second component"
assert_eq "$(nv 0.9.9.9)" "1.0.0.0" "0.9.9.9 carries into the major component"
assert_eq "$(nv 9.9.9.9)" "10.0.0.0" "9.9.9.9 increments a multi-digit major"
assert_eq "$(nv 0.1.0)" "0.1.0.1" "three-component input is normalized to four"
assert_eq "$(nv v0.2.3.4)" "0.2.3.5" "a leading v is stripped"
assert_fails "two-component version is rejected" nv 1.2
assert_fails "two-digit component is rejected" nv 0.1.0.10
assert_fails "non-numeric version is rejected" nv abc

print "# default version selection and stamping"
assert_eq "$(nv)" "0.1.0.1" "with no tags the seed file advances (0.1.0.0 -> 0.1.0.1)"

stamp RELEASE_VERSION=0.1.0.1 RELEASE_BUILD=7 >/dev/null
assert_eq "$(cat "${root}/gui/resources/release_version.asc")" "0.1.0.1" "stamp writes release_version.asc"
assert_eq "$(cat "${root}/gui/resources/release_build.asc")" "7" "stamp writes release_build.asc"
[[ -s "${root}/gui/resources/curr_version.asc" ]] && ok "stamp writes curr_version.asc" || fail "curr_version.asc missing"
if grep -q '0.1.0.1 (build 7)' "${root}/gui/resources/curr_version.asc" && \
   ! grep -q 'Host:' "${root}/gui/resources/curr_version.asc"; then
    ok "stamp contains version/build/date without hostname"
else
    fail "curr_version.asc contains stale or host-identifying data"
fi
grep -qE '^[0-9]{4}\.[0-9]{2}\.[0-9]{2}$' "${root}/gui/resources/release_date.asc" \
    && ok "stamp writes release_date.asc (YYYY.MM.DD)" || fail "release_date.asc has wrong format"
assert_eq "$(nv)" "0.1.0.2" "after stamping, the next default version self-increments"

git -C "${root}" tag v0.3.0
assert_eq "$(nv)" "0.3.0.1" "a v[0-9]* tag wins over the seed file"
git -C "${root}" tag v0.3.0.9
assert_eq "$(nv)" "0.3.1.0" "the highest version tag wins and carries"

assert_fails "stamp rejects a missing RELEASE_VERSION" stamp RELEASE_BUILD=1
assert_fails "stamp rejects a bad RELEASE_VERSION" stamp RELEASE_VERSION=1.2 RELEASE_BUILD=1
assert_fails "stamp rejects a bad RELEASE_BUILD" stamp RELEASE_VERSION=0.1.0.1 RELEASE_BUILD=abc

print "# build monotonicity"
rm -f "${counter_file}"
print '0' > "${root}/gui/resources/release_build.asc"
assert_eq "$(rb)" "1" "first reserve returns 1"
assert_eq "$(rb)" "2" "second reserve increments"
print '0' > "${root}/gui/resources/release_build.asc"
assert_eq "$(rb)" "3" "counter survives a seed restore (never backward)"
print '5' > "${root}/gui/resources/release_build.asc"
assert_eq "$(rb)" "6" "seed file acts as a floor above the counter"
print '10' > "${counter_file}"
print '5' > "${root}/gui/resources/release_build.asc"
assert_eq "$(rb)" "11" "counter above the seed wins"
assert_eq "$(rb_env ASODU_RELEASE_BUILD=100)" "100" "explicit ASODU_RELEASE_BUILD floor wins"
assert_eq "$(rb)" "101" "counter never moves backward after an explicit floor"
assert_eq "$(rb_env ASODU_RELEASE_BUILD=3)" "102" "a lower explicit floor is ignored"
assert_eq "$(rb_env RELEASE_BUILD=200)" "200" "legacy RELEASE_BUILD floor works"
assert_fails "non-integer ASODU_RELEASE_BUILD is rejected" rb_env ASODU_RELEASE_BUILD=abc
print 'junk' > "${root}/gui/resources/release_build.asc"
assert_fails "non-integer seed file is rejected" rb
print '0' > "${root}/gui/resources/release_build.asc"
print 'junk' > "${counter_file}"
assert_fails "corrupt counter file is rejected" rb
rm -f "${counter_file}"

print "# concurrent reserves"
base="$(rb)"
for i in 1 2 3; do
    rb > "${root}/par_${i}.out" &
done
wait
actual="$(cat "${root}"/par_*.out | sort -n)"
expected="$(printf '%s\n' $((base + 1)) $((base + 2)) $((base + 3)))"
assert_eq "${actual}" "${expected}" "three concurrent reserves are unique and consecutive"

print "# launcher behavior"
approot="${root}/FixtureApp.app"
mkdir -p "${approot}/Contents/MacOS" "${approot}/Contents/Resources/data"
zsh "${root}/Scripts/generate_launcher.zsh" "${approot}/Contents/MacOS/AsoduPort" asodu-gpui AsoduPort >/dev/null
cat > "${approot}/Contents/MacOS/asodu-gpui" <<'EOF'
#!/bin/sh
echo "DATA_DIR=$ASODU_DATA_DIR"
echo "DB=$ASODU_DB"
EOF
chmod +x "${approot}/Contents/MacOS/asodu-gpui"
print 'seed-v1' > "${approot}/Contents/Resources/data/asodu.db"
approot_resolved="$(cd "${approot}" && pwd -P)"
launcher="${approot}/Contents/MacOS/AsoduPort"
user_db="${root}/fakehome/Library/Application Support/ASODU Port/asodu.db"

out="$(HOME="${root}/fakehome" "${launcher}")"
user_db_resolved="$(cd "${user_db:h}" && pwd -P)/${user_db:t}"
assert_eq "$(print -r -- "${out}" | grep '^DATA_DIR=')" "DATA_DIR=${approot_resolved}/Contents/Resources/data" \
    "launcher sets ASODU_DATA_DIR to Contents/Resources/data"
assert_eq "$(print -r -- "${out}" | grep '^DB=')" "DB=${user_db_resolved}" \
    "launcher sets ASODU_DB to the Application Support path"
assert_eq "$(cat "${user_db}")" "seed-v1" "first launch seeds the user DB from the bundle"

print 'user-data' > "${user_db}"
HOME="${root}/fakehome" "${launcher}" >/dev/null
assert_eq "$(cat "${user_db}")" "user-data" "second launch preserves the user DB"
assert_eq "$(cat "${approot}/Contents/Resources/data/asodu.db")" "seed-v1" "bundled seed DB is never modified"

out="$(HOME="${root}/fakehome" ASODU_DATA_DIR=/custom/data "${launcher}")"
assert_eq "$(print -r -- "${out}" | grep '^DATA_DIR=')" "DATA_DIR=/custom/data" \
    "ASODU_DATA_DIR override is respected"

assert_fails "ASODU_DB inside the bundle is rejected" \
    env HOME="${root}/fakehome" ASODU_DB="${approot_resolved}/Contents/Resources/data/asodu.db" "${launcher}"
assert_eq "$(cat "${approot}/Contents/Resources/data/asodu.db")" "seed-v1" \
    "rejected ASODU_DB override leaves the bundled seed unchanged"

assert_fails "ASODU_DB elsewhere inside the app is rejected" \
    env HOME="${root}/fakehome" ASODU_DB="${approot_resolved}/Contents/MacOS/new.db" "${launcher}"
assert_fails "ASODU_DB dot-dot aliases are rejected" \
    env HOME="${root}/fakehome" ASODU_DB="${approot_resolved}/Contents/MacOS/../Resources/data/new.db" "${launcher}"
assert_fails "relative ASODU_DB is rejected" \
    env HOME="${root}/fakehome" ASODU_DB=relative.db "${launcher}"
ln -s "${approot_resolved}" "${root}/app-link"
assert_fails "symlinked parent into the app is rejected" \
    env HOME="${root}/fakehome" ASODU_DB="${root}/app-link/Contents/MacOS/new.db" "${launcher}"
ln -s "${approot_resolved}/Contents/Resources/data/asodu.db" "${root}/seed-link.db"
assert_fails "symbolic link to the bundled seed is rejected" \
    env HOME="${root}/fakehome" ASODU_DB="${root}/seed-link.db" "${launcher}"
ln "${approot_resolved}/Contents/Resources/data/asodu.db" "${root}/seed-hardlink.db"
assert_fails "hard link to the bundled seed is rejected" \
    env HOME="${root}/fakehome" ASODU_DB="${root}/seed-hardlink.db" "${launcher}"
assert_eq "$(cat "${approot_resolved}/Contents/Resources/data/asodu.db")" "seed-v1" \
    "all rejected launcher aliases preserve the bundled seed"

print "# concurrent first launch"
dd if=/dev/zero of="${approot_resolved}/Contents/Resources/data/asodu.db" bs=1m count=16 2>/dev/null
cat > "${approot_resolved}/Contents/MacOS/asodu-gpui" <<'EOF'
#!/bin/zsh
cmp -s "$ASODU_DB" "$ASODU_DATA_DIR/asodu.db" || exit 91
EOF
chmod +x "${approot_resolved}/Contents/MacOS/asodu-gpui"
concurrent_home="${root}/concurrent-home"
concurrent_db="${concurrent_home}/Library/Application Support/ASODU Port/asodu.db"
pids=()
for i in 1 2 3 4 5 6; do
    HOME="${concurrent_home}" "${launcher}" > "${root}/concurrent-${i}.log" 2>&1 &
    pids+=("$!")
done
for pid in "${pids[@]}"; do
    if ! wait "${pid}"; then
        cat "${root}"/concurrent-*.log >&2
        fail "concurrent launcher observed a partial database"
    fi
done
cmp -s "${approot_resolved}/Contents/Resources/data/asodu.db" "${concurrent_db}" \
    && ok "concurrent first launches install one complete user DB" \
    || fail "concurrent user DB differs from the seed"
if find "${concurrent_db:h}" -name '.asodu-db.seed.??????' -print | grep -q .; then
    fail "concurrent launch left temporary seed files"
else
    ok "concurrent launch leaves no temporary seed files"
fi

print "# automatic publish wrapper"
publish_root="${root}/publish-fixture"
mkdir -p "${publish_root}/Scripts" "${publish_root}/fakebin"
cp "${SCRIPT_DIR}/publish_release.zsh" "${publish_root}/Scripts/"
cat > "${publish_root}/Scripts/release.zsh" <<'EOF'
#!/usr/bin/env zsh
print -r -- "IDENTITY=$ASODU_SIGN_IDENTITY"
print -r -- "TEAM=$ASODU_TEAM_ID"
print -r -- "ARGS=$*"
EOF
chmod +x "${publish_root}/Scripts/release.zsh"
cat > "${publish_root}/fakebin/security" <<'EOF'
#!/bin/sh
cat <<'IDENTITIES'
  1) HASH1 "Apple Development: Test User (A1B2C3D4E5)"
  2) HASH2 "Developer ID Application: Test User (A1B2C3D4E5)"
IDENTITIES
EOF
chmod +x "${publish_root}/fakebin/security"
out="$(env -u ASODU_SIGN_IDENTITY -u ASODU_TEAM_ID \
    PATH="${publish_root}/fakebin:${PATH}" \
    zsh "${publish_root}/Scripts/publish_release.zsh" --notarize)"
assert_eq "$(print -r -- "${out}" | grep '^IDENTITY=')" \
    "IDENTITY=Developer ID Application: Test User (A1B2C3D4E5)" \
    "publish wrapper auto-selects one Developer ID identity"
assert_eq "$(print -r -- "${out}" | grep '^TEAM=')" "TEAM=A1B2C3D4E5" \
    "publish wrapper extracts the team ID"
assert_eq "$(print -r -- "${out}" | grep '^ARGS=')" "ARGS=--publish --notarize" \
    "publish wrapper forwards publish and notarize options"
cat > "${publish_root}/fakebin/security" <<'EOF'
#!/bin/sh
cat <<'IDENTITIES'
  1) HASH1 "Developer ID Application: First User (A1B2C3D4E5)"
  2) HASH2 "Developer ID Application: Second User (F6E5D4C3B2)"
IDENTITIES
EOF
chmod +x "${publish_root}/fakebin/security"
if env -u ASODU_SIGN_IDENTITY -u ASODU_TEAM_ID \
    PATH="${publish_root}/fakebin:${PATH}" \
    zsh "${publish_root}/Scripts/publish_release.zsh" \
    > "${publish_root}/ambiguous.log" 2>&1; then
    fail "ambiguous Developer ID identities were not rejected"
fi
grep -q 'found 2' "${publish_root}/ambiguous.log" \
    && ok "ambiguous Developer ID identities fail before publishing" \
    || { cat "${publish_root}/ambiguous.log" >&2; fail "unexpected identity ambiguity error"; }
out="$(env PATH="${publish_root}/fakebin:${PATH}" \
    ASODU_SIGN_IDENTITY='Developer ID Application: Explicit User (F6E5D4C3B2)' \
    ASODU_TEAM_ID='F6E5D4C3B2' \
    zsh "${publish_root}/Scripts/publish_release.zsh")"
assert_eq "$(print -r -- "${out}" | grep '^IDENTITY=')" \
    "IDENTITY=Developer ID Application: Explicit User (F6E5D4C3B2)" \
    "explicit signing identity overrides auto-detection"
assert_eq "$(print -r -- "${out}" | grep '^ARGS=')" "ARGS=--publish" \
    "publish wrapper always enables GitHub publishing"

print "# partial stamp backup failure"
backup_root="${root}/backup-fixture"
git init -q "${backup_root}"
mkdir -p "${backup_root}/Scripts" "${backup_root}/gui/resources" \
    "${backup_root}/output" "${backup_root}/fakebin"
cp "${SCRIPT_DIR}/"*.zsh "${backup_root}/Scripts/"
print '0.1.0.0' > "${backup_root}/gui/resources/release_version.asc"
print '0' > "${backup_root}/gui/resources/release_build.asc"
print 'fixture' > "${backup_root}/output/dmg_background.png"
cat > "${backup_root}/fakebin/cp" <<'EOF'
#!/bin/sh
case "${1:-}" in
    *release_build.asc)
        echo 'INJECTED_BACKUP_FAILURE' >&2
        exit 73
        ;;
esac
exec /bin/cp "$@"
EOF
chmod +x "${backup_root}/fakebin/cp"
if env PATH="${backup_root}/fakebin:${PATH}" \
    ASODU_RELEASE_OUTPUT_DIR="${backup_root}/output" \
    zsh "${backup_root}/Scripts/release.zsh" --allow-dirty \
    > "${backup_root}/failure.log" 2>&1; then
    fail "partial stamp backup unexpectedly allowed release to continue"
fi
grep -q 'INJECTED_BACKUP_FAILURE' "${backup_root}/failure.log" \
    && ok "backup failure injection reached the stamp backup" \
    || { cat "${backup_root}/failure.log" >&2; fail "release failed before the injected backup error"; }
assert_eq "$(cat "${backup_root}/gui/resources/release_version.asc")" "0.1.0.0" \
    "partial backup preserves the original version seed"
assert_eq "$(cat "${backup_root}/gui/resources/release_build.asc")" "0" \
    "partial backup preserves the original build seed"
if [[ ! -e "${backup_root}/gui/resources/curr_version.asc" && ! -e "${backup_root}/gui/resources/release_date.asc" ]]; then
    ok "partial backup does not delete originally absent stamps"
else
    fail "partial backup created or removed generated stamps"
fi

print ""
print "✅ All ${checks} release automation checks passed (fixture: ${root})"
