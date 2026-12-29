#!/usr/bin/env zsh
# Scripts/release.zsh — AsoduPort release packaging (macOS .app + DMG) with
# optional notarization and GitHub publishing.
#
# Usage:
#   zsh Scripts/release.zsh [version] [--publish] [--notarize] [--allow-dirty]
#
# For one-command GitHub publishing with automatic Developer ID/team detection,
# use Scripts/publish_release.zsh instead.
#
# With no version argument the next four-component RELEASE version is computed
# automatically (latest v[0-9]* tag, else the gui/resources/release_version.asc
# seed) and the next monotonic build number is reserved. The Cargo workspace
# version stays three-component SemVer and is never modified.
#
# The default is LOCAL ONLY: nothing is tagged, pushed, or uploaded unless
# --publish is passed explicitly. ASODU_RELEASE_LOCAL_ONLY=1 is accepted as an
# explicit local-only marker and conflicts with --publish.
#
# Options:
#   --publish      Strict preflight, then tag v<version>, push the tag and
#                  create/update the GitHub release with the DMG.
#   --notarize     Submit the DMG to Apple notarytool, staple and validate.
#                  Requires a Developer ID identity and notary credentials.
#   --allow-dirty  Allow a dirty working tree for LOCAL packaging only.
#                  Never honored together with --publish.
#
# Environment (no credentials are hardcoded):
#   ASODU_REPO                 GitHub slug, default senatov/AsoduPort
#   ASODU_RELEASE_BRANCH       Branch required for publishing, default main
#   ASODU_RELEASE_BUILD        Explicit build-number floor (RELEASE_BUILD also
#                              accepted); a lower value never moves the counter back
#   ASODU_RELEASE_LOCAL_ONLY=1 Explicit local-only marker
#   ASODU_RELEASE_ALLOW_DIRTY=1 Same as --allow-dirty (local only)
#   ASODU_RELEASE_CI=1         Accept detached HEAD in CI (branch from
#                              ASODU_RELEASE_BRANCH)
#   ASODU_RELEASE_CLOBBER=1    Replace assets on an existing GitHub release
#   ASODU_RELEASE_VERSION_SKIP=1 Allow an explicit version that skips the sequence
#   ASODU_RELEASE_OUTPUT_DIR   Artifact directory, default build/release
#   ASODU_RELEASE_NOTES_FILE   Custom release notes markdown file
#   ASODU_RELEASE_SKIP_DMG=1   Packaging test: stop after signing the .app
#                              (never combinable with --publish/--notarize)
#   ASODU_RELEASE_SKIP_FINDER=1 Headless DMG creation without Finder AppleScript
#   ASODU_SIGN_IDENTITY        codesign identity, e.g. "Developer ID Application: …"
#   ASODU_TEAM_ID              Apple team ID, verified against the signature
#   ASODU_ENTITLEMENTS         Optional entitlements plist for hardened runtime
#   ASODU_KEYCHAIN_PROFILE     notarytool keychain profile (local notarization)
#   ASODU_NOTARY_KEY           notarytool API key (.p8 contents, e.g. in CI)
#   ASODU_NOTARY_KEY_ID        API key id (with ASODU_NOTARY_KEY)
#   ASODU_NOTARY_ISSUER        API issuer id (with ASODU_NOTARY_KEY)
#   ASODU_BUNDLE_ID            Default com.senatov.AsoduPort
#   ASODU_APP_NAME             Default AsoduPort
#   ASODU_BINARY_NAME          Default asodu-gpui (the cargo -p package binary)
#   ASODU_MIN_MACOS            LSMinimumSystemVersion, default 12.0
#   GH_TOKEN                   GitHub token for gh (CI); locally use gh auth login
#
# Safety: mounts and staging directories are cleaned up via traps; generated
# version stamps (gui/resources/*.asc) are restored from backup when the
# release fails. The canonical data/asodu.db is only ever copied, never used
# as a write fixture. The generated launcher serves read-only resources from
# Contents/Resources/data (ASODU_DATA_DIR) and seeds the user database at
# ~/Library/Application Support/ASODU Port/asodu.db (ASODU_DB) on first launch
# only; the seed DB inside the .app bundle is never written.

set -euo pipefail

SCRIPT_DIR="${0:A:h}"
PROJECT_DIR="${SCRIPT_DIR:h}"
cd "${PROJECT_DIR}"

# ── Configuration ────────────────────────────────────────────────────────────
APP_NAME="${ASODU_APP_NAME:-AsoduPort}"
BINARY_NAME="${ASODU_BINARY_NAME:-asodu-gpui}"
BUNDLE_ID="${ASODU_BUNDLE_ID:-com.senatov.AsoduPort}"
MIN_MACOS="${ASODU_MIN_MACOS:-12.0}"
ASODU_REPO="${ASODU_REPO:-senatov/AsoduPort}"
RELEASE_BRANCH="${ASODU_RELEASE_BRANCH:-main}"
RUST_TOOLCHAIN="1.101.0"
CARGO_PACKAGE="asodu-gpui"
OUTPUT_DIR="${ASODU_RELEASE_OUTPUT_DIR:-${PROJECT_DIR}/build/release}"
SIGN_IDENTITY="${ASODU_SIGN_IDENTITY:-}"
TEAM_ID="${ASODU_TEAM_ID:-}"
ENTITLEMENTS="${ASODU_ENTITLEMENTS:-}"
KEYCHAIN_PROFILE="${ASODU_KEYCHAIN_PROFILE:-}"
NOTARY_KEY="${ASODU_NOTARY_KEY:-}"
NOTARY_KEY_ID="${ASODU_NOTARY_KEY_ID:-}"
NOTARY_ISSUER="${ASODU_NOTARY_ISSUER:-}"
ALLOW_DIRTY="${ASODU_RELEASE_ALLOW_DIRTY:-0}"
CLOBBER="${ASODU_RELEASE_CLOBBER:-0}"
VERSION_SKIP="${ASODU_RELEASE_VERSION_SKIP:-0}"
CI_MODE="${ASODU_RELEASE_CI:-0}"

PUBLISH=false
NOTARIZE=false
EXPLICIT_VERSION=""

fail() {
    print -u2 "❌ $*"
    exit 1
}

# ── Args ─────────────────────────────────────────────────────────────────────
for arg in "$@"; do
    case "${arg}" in
        --publish)     PUBLISH=true ;;
        --notarize)    NOTARIZE=true ;;
        --allow-dirty) ALLOW_DIRTY=1 ;;
        --*)           fail "Unknown option: ${arg}" ;;
        *)
            if [[ -n "${EXPLICIT_VERSION}" ]]; then
                fail "Only one version argument is allowed."
            fi
            EXPLICIT_VERSION="${arg#v}"
            ;;
    esac
done

if [[ "${PUBLISH}" == true && "${ASODU_RELEASE_LOCAL_ONLY:-0}" == "1" ]]; then
    fail "ASODU_RELEASE_LOCAL_ONLY=1 conflicts with --publish. Unset it or drop --publish."
fi
if [[ "${PUBLISH}" == true && "${ALLOW_DIRTY}" == "1" ]]; then
    fail "--allow-dirty/ASODU_RELEASE_ALLOW_DIRTY cannot be used with --publish."
fi
SKIP_DMG="${ASODU_RELEASE_SKIP_DMG:-0}"
if [[ "${SKIP_DMG}" == "1" && ( "${PUBLISH}" == true || "${NOTARIZE}" == true ) ]]; then
    fail "ASODU_RELEASE_SKIP_DMG=1 cannot be combined with --publish or --notarize."
fi

# ── State tracked for cleanup traps ──────────────────────────────────────────
TEMP_DMG_DEVICE=""
RW_IMAGE=""
STAGE_DIR=""
DMG_STAGE=""
STAMP_BACKUP_DIR=""
STAMP_BACKUP_COMPLETE=false
NOTARY_KEY_FILE=""
NOTES_FILE=""
RELEASE_SUCCEEDED=false
RELEASE_EXISTS=false
TAG_EXISTS=false
DMG=""

source "${SCRIPT_DIR}/dmg_image_commands.zsh"

restore_version_stamps() {
    if [[ "${STAMP_BACKUP_COMPLETE}" != true || -z "${STAMP_BACKUP_DIR}" || ! -d "${STAMP_BACKUP_DIR}" ]]; then
        return 0
    fi
    local f
    local failed=0
    for f in release_version.asc release_build.asc curr_version.asc release_date.asc; do
        if [[ -f "${STAMP_BACKUP_DIR}/${f}" ]]; then
            if ! cp "${STAMP_BACKUP_DIR}/${f}" "${PROJECT_DIR}/gui/resources/${f}"; then
                print -u2 "❌ Could not restore ${f}; backup preserved at ${STAMP_BACKUP_DIR}"
                failed=1
            fi
        elif ! rm -f "${PROJECT_DIR}/gui/resources/${f}"; then
            print -u2 "❌ Could not remove generated ${f}; backup preserved at ${STAMP_BACKUP_DIR}"
            failed=1
        fi
    done
    return ${failed}
}

cleanup() {
    local exit_code=$?
    set +e
    if [[ -n "${TEMP_DMG_DEVICE}" ]]; then
        dmg_image_detach "${TEMP_DMG_DEVICE}" >/dev/null 2>&1
        TEMP_DMG_DEVICE=""
    fi
    if [[ -n "${RW_IMAGE}" ]]; then
        dmg_image_remove_rw "${RW_IMAGE}" >/dev/null 2>&1
        RW_IMAGE=""
    fi
    [[ -n "${DMG_STAGE}" && -d "${DMG_STAGE}" ]] && rm -rf "${DMG_STAGE}"
    [[ -n "${STAGE_DIR}" && -d "${STAGE_DIR}" ]] && rm -rf "${STAGE_DIR}"
    [[ -n "${NOTARY_KEY_FILE}" && -f "${NOTARY_KEY_FILE}" ]] && rm -f "${NOTARY_KEY_FILE}"
    [[ -n "${NOTES_FILE}" && -f "${NOTES_FILE}" && "${NOTES_FILE}" == /tmp/* ]] && rm -f "${NOTES_FILE}"
    local preserve_stamp_backup=false
    if [[ "${RELEASE_SUCCEEDED}" != true && "${STAMP_BACKUP_COMPLETE}" == true && -n "${STAMP_BACKUP_DIR}" && -d "${STAMP_BACKUP_DIR}" ]]; then
        if restore_version_stamps; then
            if (( exit_code != 0 )); then
                echo "   Release did not complete; generated version stamps were restored."
            fi
        else
            preserve_stamp_backup=true
        fi
    fi
    if [[ "${preserve_stamp_backup}" == true ]]; then
        echo "   Stamp backup preserved at ${STAMP_BACKUP_DIR}"
    elif [[ -n "${STAMP_BACKUP_DIR}" && -d "${STAMP_BACKUP_DIR}" ]]; then
        rm -rf "${STAMP_BACKUP_DIR}"
    fi
    return ${exit_code}
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

# ── Preflight ────────────────────────────────────────────────────────────────
echo "═══════════════════════════════════════════"
if [[ "${PUBLISH}" == true ]]; then
    echo "  AsoduPort Release (publish mode)"
else
    echo "  AsoduPort Release (local only)"
fi
echo "═══════════════════════════════════════════"

command -v rustup >/dev/null 2>&1 || fail "rustup not found. Install Rust via rustup first."
rustup toolchain list | grep "^${RUST_TOOLCHAIN}" >/dev/null || \
    fail "Rust ${RUST_TOOLCHAIN} toolchain is missing. Run: rustup toolchain install ${RUST_TOOLCHAIN}"
command -v git >/dev/null 2>&1 || fail "git not found."
[[ -e "${PROJECT_DIR}/.git" ]] || fail "${PROJECT_DIR} is not a git checkout."

CURRENT_BRANCH="$(git branch --show-current)"
if [[ -z "${CURRENT_BRANCH}" ]]; then
    if [[ "${CI_MODE}" == "1" ]]; then
        CURRENT_BRANCH="${RELEASE_BRANCH}"
    else
        fail "Detached HEAD. Checkout ${RELEASE_BRANCH} before releasing."
    fi
fi

if [[ -n "$(git status --porcelain)" ]]; then
    if [[ "${PUBLISH}" == true ]]; then
        git status --short >&2
        fail "Working tree is not clean. Commit release preparation changes first."
    elif [[ "${ALLOW_DIRTY}" == "1" ]]; then
        echo "⚠️  Working tree is dirty; continuing because this is a local-only run (--allow-dirty)."
    else
        git status --short >&2
        fail "Working tree is not clean. Commit first, or pass --allow-dirty for a local-only packaging run."
    fi
fi

if [[ "${PUBLISH}" == true ]]; then
    [[ "${CURRENT_BRANCH}" == "${RELEASE_BRANCH}" ]] || \
        fail "Publishing requires branch ${RELEASE_BRANCH} (currently: ${CURRENT_BRANCH})."
    command -v gh >/dev/null 2>&1 || fail "gh not found. Install: brew install gh && gh auth login"
    gh auth status >/dev/null 2>&1 || fail "gh not authenticated. Run: gh auth login (or set GH_TOKEN)."
    origin_url="$(git remote get-url origin 2>/dev/null || true)"
    [[ "${origin_url}" == *"${ASODU_REPO}"* ]] || \
        fail "origin (${origin_url:-none}) does not match ASODU_REPO=${ASODU_REPO}."
    [[ -n "${SIGN_IDENTITY}" ]] || \
        fail "Publishing requires a signing identity. Set ASODU_SIGN_IDENTITY, e.g. \"Developer ID Application: Name (TEAMID)\"."
    [[ -n "${TEAM_ID}" ]] || fail "Publishing requires ASODU_TEAM_ID."
    if [[ "${CI_MODE}" == "1" ]]; then
        requested_build="${ASODU_RELEASE_BUILD:-${RELEASE_BUILD:-}}"
        [[ "${requested_build}" =~ '^[1-9][0-9]*$' ]] || \
            fail "CI publishing requires a positive explicit ASODU_RELEASE_BUILD floor; ephemeral runner counters are not persistent."
    fi
fi

if [[ "${NOTARIZE}" == true ]]; then
    [[ -n "${SIGN_IDENTITY}" ]] || \
        fail "Notarization requires a Developer ID identity. Set ASODU_SIGN_IDENTITY."
    [[ -n "${TEAM_ID}" ]] || fail "Notarization requires ASODU_TEAM_ID."
    if [[ "${CI_MODE}" == "1" ]]; then
        [[ -n "${NOTARY_KEY}" && -n "${NOTARY_KEY_ID}" && -n "${NOTARY_ISSUER}" ]] || \
            fail "CI notarization requires the complete ASODU_NOTARY_KEY / _KEY_ID / _ISSUER triple; keychain profiles are not available on runners."
    else
        if [[ -z "${KEYCHAIN_PROFILE}" && -z "${NOTARY_KEY}" ]]; then
            fail "Notarization requires credentials: set ASODU_KEYCHAIN_PROFILE (xcrun notarytool store-credentials …) or ASODU_NOTARY_KEY + ASODU_NOTARY_KEY_ID + ASODU_NOTARY_ISSUER."
        fi
        if [[ -n "${NOTARY_KEY}" && ( -z "${NOTARY_KEY_ID}" || -z "${NOTARY_ISSUER}" ) ]]; then
            fail "ASODU_NOTARY_KEY requires ASODU_NOTARY_KEY_ID and ASODU_NOTARY_ISSUER."
        fi
    fi
fi

mkdir -p "${OUTPUT_DIR}"
DMG_BG="${OUTPUT_DIR}/dmg_background.png"
if [[ ! -f "${DMG_BG}" ]] && ! command -v rsvg-convert >/dev/null 2>&1; then
    fail "rsvg-convert is required to render Scripts/dmg_background.svg (brew install librsvg)."
fi

# ── Step 1: Version ──────────────────────────────────────────────────────────
echo "[1/9] Determining release version..."
if [[ -n "${EXPLICIT_VERSION}" ]]; then
    VERSION="${EXPLICIT_VERSION}"
    if [[ "${PUBLISH}" == true && "${VERSION_SKIP}" != "1" ]]; then
        expected="$(zsh "${SCRIPT_DIR}/next_release_version.zsh")"
        [[ "${VERSION}" == "${expected}" ]] || \
            fail "Version ${VERSION} does not follow the automatic sequence (expected ${expected}). Set ASODU_RELEASE_VERSION_SKIP=1 to override."
    fi
else
    VERSION="$(zsh "${SCRIPT_DIR}/next_release_version.zsh")"
fi
[[ "${VERSION}" =~ '^[0-9]+\.[0-9]\.[0-9]\.[0-9]$' ]] || \
    fail "Invalid version '${VERSION}'. Expected four components, e.g. 0.1.0.1."
TAG="v${VERSION}"
echo "   Version: ${VERSION} (${TAG})"

if [[ "${PUBLISH}" == true ]]; then
    RELEASE_EXISTS=false
    TAG_EXISTS=false
    if gh release view "${TAG}" --repo "${ASODU_REPO}" >/dev/null 2>&1; then
        [[ "${CLOBBER}" == "1" ]] || \
            fail "GitHub release ${TAG} exists. Set ASODU_RELEASE_CLOBBER=1 to replace its assets."
        [[ "$(gh release view "${TAG}" --repo "${ASODU_REPO}" --json isImmutable --jq '.isImmutable')" != "true" ]] || \
            fail "GitHub release ${TAG} is immutable; create a new version instead."
        RELEASE_EXISTS=true
    fi

    head_sha="$(git rev-parse HEAD)"
    local_target="$(git rev-list -n 1 "${TAG}" 2>/dev/null || true)"
    remote_target="$(git ls-remote --tags origin "refs/tags/${TAG}^{}" 2>/dev/null | awk 'NR == 1 { print $1 }')"
    if [[ -z "${remote_target}" ]]; then
        remote_target="$(git ls-remote --tags origin "refs/tags/${TAG}" 2>/dev/null | awk 'NR == 1 { print $1 }')"
    fi
    if [[ -n "${local_target}" || -n "${remote_target}" ]]; then
        [[ "${RELEASE_EXISTS}" == true ]] || \
            fail "Tag ${TAG} already exists without an editable GitHub release."
        [[ -z "${local_target}" || "${local_target}" == "${head_sha}" ]] || \
            fail "Local tag ${TAG} points to a different commit; refusing to move it."
        [[ -z "${remote_target}" || "${remote_target}" == "${head_sha}" ]] || \
            fail "Remote tag ${TAG} points to a different commit; refusing to move it."
        TAG_EXISTS=true
        echo "   Existing release ${TAG} will be rebuilt at the same HEAD (clobber mode)."
    fi
fi

# ── Step 2: Reserve build + stamp version files ─────────────────────────────
echo "[2/9] Reserving build number and stamping version files..."
RELEASE_BUILD="$(zsh "${SCRIPT_DIR}/reserve_release_build.zsh" "${PROJECT_DIR}")"
if [[ "${CI_MODE}" == "1" && "${PUBLISH}" == true && "${RELEASE_BUILD}" != "${requested_build}" ]]; then
    fail "Reserved build ${RELEASE_BUILD} does not match the explicit CI floor ${requested_build}; choose a higher build input."
fi
echo "   Build: ${RELEASE_BUILD}"

STAMP_BACKUP_DIR="$(mktemp -d /tmp/asodu_release_stamp.XXXXXX)"
for f in release_version.asc release_build.asc curr_version.asc release_date.asc; do
    if [[ -f "${PROJECT_DIR}/gui/resources/${f}" ]]; then
        cp "${PROJECT_DIR}/gui/resources/${f}" "${STAMP_BACKUP_DIR}/${f}"
    fi
done
STAMP_BACKUP_COMPLETE=true

RELEASE_VERSION="${VERSION}" RELEASE_BUILD="${RELEASE_BUILD}" \
    zsh "${SCRIPT_DIR}/stamp_version.zsh"

# ── Step 3: Build ────────────────────────────────────────────────────────────
echo "[3/9] Building ${CARGO_PACKAGE} (release) with rustup run ${RUST_TOOLCHAIN} cargo..."
BUILD_LOG="${OUTPUT_DIR}/build.log"
rustup run "${RUST_TOOLCHAIN}" cargo build --release -p "${CARGO_PACKAGE}" 2>&1 | tee "${BUILD_LOG}"
if [[ ${pipestatus[1]} -ne 0 ]]; then
    fail "Cargo build failed. Log: ${BUILD_LOG}"
fi

BINARY="${PROJECT_DIR}/target/release/${BINARY_NAME}"
[[ -x "${BINARY}" ]] || fail "Built binary not found or not executable: ${BINARY}"
file "${BINARY}" | grep 'Mach-O' >/dev/null || fail "Built binary is not a Mach-O executable: ${BINARY}"
echo "   Binary: ${BINARY} ($(du -sh "${BINARY}" | cut -f1), arch: $(lipo -archs "${BINARY}" 2>/dev/null || echo unknown))"

# ── Step 4: Stage the .app bundle ────────────────────────────────────────────
echo "[4/9] Staging ${APP_NAME}.app..."
STAGE_DIR="$(mktemp -d /tmp/asodu_app_stage.XXXXXX)"
APP="${STAGE_DIR}/${APP_NAME}.app"
mkdir -p "${APP}/Contents/MacOS" "${APP}/Contents/Resources/data/slides"

# Icon: prefer a tracked gui/resources/AppIcon.icns, else render the SVG.
ICON=""
if [[ -f "${PROJECT_DIR}/gui/resources/AppIcon.icns" ]]; then
    ICON="${PROJECT_DIR}/gui/resources/AppIcon.icns"
elif zsh "${SCRIPT_DIR}/generate_app_icon.zsh" "${STAGE_DIR}/AppIcon.icns" && [[ -f "${STAGE_DIR}/AppIcon.icns" ]]; then
    ICON="${STAGE_DIR}/AppIcon.icns"
fi
if [[ -n "${ICON}" ]]; then
    cp "${ICON}" "${APP}/Contents/Resources/AppIcon.icns"
    echo "   Icon: ${ICON}"
else
    echo "   ⚠️  No app icon available; continuing without one."
fi

cp "${BINARY}" "${APP}/Contents/MacOS/${BINARY_NAME}"

# Launcher: serve read-only resources from the bundle via ASODU_DATA_DIR and
# seed the user database in Application Support via ASODU_DB on first launch
# only. The seed database inside the .app bundle is never opened for writing.
LAUNCHER="${APP}/Contents/MacOS/${APP_NAME}"
zsh "${SCRIPT_DIR}/generate_launcher.zsh" "${LAUNCHER}" "${BINARY_NAME}" "${APP_NAME}" >/dev/null

# Info.plist (CFBundleShortVersionString = four-component RELEASE version,
# CFBundleVersion = monotonic build number).
ICON_PLIST=""
if [[ -n "${ICON}" ]]; then
    ICON_PLIST="    <key>CFBundleIconFile</key>
    <string>AppIcon</string>
"
fi
cat > "${APP}/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key>
    <string>${APP_NAME}</string>
    <key>CFBundleDisplayName</key>
    <string>${APP_NAME}</string>
    <key>CFBundleIdentifier</key>
    <string>${BUNDLE_ID}</string>
    <key>CFBundleExecutable</key>
    <string>${APP_NAME}</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>CFBundleShortVersionString</key>
    <string>${VERSION}</string>
    <key>CFBundleVersion</key>
    <string>${RELEASE_BUILD}</string>
    <key>LSMinimumSystemVersion</key>
    <string>${MIN_MACOS}</string>
    <key>NSHighResolutionCapable</key>
    <true/>
    <key>NSPrincipalClass</key>
    <string>NSApplication</string>
${ICON_PLIST}</dict>
</plist>
PLIST
print -r -- 'APPL????' > "${APP}/Contents/PkgInfo"

# Stage canonical data as copies (never write to the source files).
DATA_SRC="${PROJECT_DIR}/data"
[[ -f "${DATA_SRC}/asodu.db" ]] || fail "Missing canonical data file: ${DATA_SRC}/asodu.db"
[[ -f "${DATA_SRC}/animations.json" ]] || fail "Missing canonical data file: ${DATA_SRC}/animations.json"
slides=("${DATA_SRC}"/slides/*.json(N))
(( $#slides >= 1 )) || fail "No slide JSON files found in ${DATA_SRC}/slides."
cp "${DATA_SRC}/asodu.db" "${APP}/Contents/Resources/data/asodu.db"
cp "${DATA_SRC}/animations.json" "${APP}/Contents/Resources/data/animations.json"
cp "${slides[@]}" "${APP}/Contents/Resources/data/slides/"

# Stage the version stamps for runtime inspection.
for f in release_version.asc release_build.asc curr_version.asc release_date.asc; do
    cp "${PROJECT_DIR}/gui/resources/${f}" "${APP}/Contents/Resources/${f}"
done

ASODU_SOURCE_DIR="${PROJECT_DIR}" \
    zsh "${SCRIPT_DIR}/verify_release_bundle.zsh" "${APP}" "${VERSION}" "${RELEASE_BUILD}"

# ── Step 5: Sign ─────────────────────────────────────────────────────────────
echo "[5/9] Signing ${APP_NAME}.app..."
if [[ -n "${SIGN_IDENTITY}" ]]; then
    security find-identity -v -p codesigning 2>/dev/null | grep -F "${SIGN_IDENTITY}" >/dev/null || \
        fail "Signing identity not found in any keychain: ${SIGN_IDENTITY}. Import the Developer ID certificate or unlock the keychain."
    sign_args=(--force --deep --sign "${SIGN_IDENTITY}" --options runtime --timestamp)
    if [[ -n "${ENTITLEMENTS}" ]]; then
        [[ -f "${ENTITLEMENTS}" ]] || fail "Entitlements file not found: ${ENTITLEMENTS}"
        sign_args+=(--entitlements "${ENTITLEMENTS}")
    fi
    codesign "${sign_args[@]}" "${APP}"
    codesign --verify --deep --strict --verbose=2 "${APP}"
    if [[ -n "${TEAM_ID}" ]]; then
        if ! signature_dump="$(codesign -dvv "${APP}" 2>&1)"; then
            print -u2 "${signature_dump}"
            fail "Could not inspect the signed app TeamIdentifier."
        fi
        if [[ "${signature_dump}" != *"TeamIdentifier=${TEAM_ID}"* ]]; then
            print -u2 "${signature_dump}"
            fail "Signed app TeamIdentifier does not match ASODU_TEAM_ID=${TEAM_ID}."
        fi
        echo "   ✅ Developer ID signature verified (team ${TEAM_ID}, hardened runtime)"
    else
        echo "   ✅ Signature verified"
    fi
else
    codesign --force --deep --sign - "${APP}"
    codesign --verify --deep --strict --verbose=2 "${APP}"
    echo "   ⚠️  Ad-hoc signed. Set ASODU_SIGN_IDENTITY (and ASODU_TEAM_ID) for a Developer ID release."
fi

# ── Step 6: Create the DMG ───────────────────────────────────────────────────
if [[ "${SKIP_DMG}" == "1" ]]; then
    echo "[6/9] DMG creation skipped (ASODU_RELEASE_SKIP_DMG=1, packaging test)."
else
    echo "[6/9] Creating compressed UDZO DMG..."
if [[ ! -f "${DMG_BG}" ]]; then
    zsh "${SCRIPT_DIR}/generate_dmg_background.zsh" "${DMG_BG}"
fi

DMG="${OUTPUT_DIR}/${APP_NAME}-${VERSION}.dmg"
DMG_VOL="${APP_NAME}"
dmg_image_select_backend
echo "   Disk image backend: ${DMG_IMAGE_BACKEND}"
if [[ "${DMG_IMAGE_BACKEND}" == diskutil ]]; then
    RW_IMAGE="${OUTPUT_DIR}/.${APP_NAME}-${VERSION}-rw.sparsebundle"
else
    RW_IMAGE="${OUTPUT_DIR}/.${APP_NAME}-${VERSION}-rw.dmg"
fi

DMG_STAGE="$(mktemp -d /tmp/asodu_dmg_stage.XXXXXX)"
cp -R "${APP}" "${DMG_STAGE}/"
ln -s /Applications "${DMG_STAGE}/Applications"
if [[ -n "${ICON}" ]]; then
    cp "${ICON}" "${DMG_STAGE}/.VolumeIcon.icns"
fi

dmg_image_remove_rw "${RW_IMAGE}"
rm -f "${DMG}"
dmg_image_create_rw "${DMG_STAGE}" "${DMG_VOL}" "${RW_IMAGE}"

MOUNT_OUT="$(dmg_image_attach "${RW_IMAGE}" readwrite | grep '/Volumes/')"
DEVICE="$(print -r -- "${MOUNT_OUT}" | head -1 | awk '{print $1}')"
MOUNT_PT="$(print -r -- "${MOUNT_OUT}" | head -1 | sed 's|.*\(/Volumes/.*\)|\1|')"
TEMP_DMG_DEVICE="${DEVICE}"
sleep 2

mkdir -p "${MOUNT_PT}/.background"
cp "${DMG_BG}" "${MOUNT_PT}/.background/background.png"

if [[ "${ASODU_RELEASE_SKIP_FINDER:-0}" == "1" ]]; then
    echo "   Finder styling skipped (ASODU_RELEASE_SKIP_FINDER=1, headless mode)."
else
    echo "   Styling DMG window..."
    osascript <<APPLESCRIPT
tell application "Finder"
    set dmgDisk to POSIX file "${MOUNT_PT}" as alias
    set dmgWindow to make new Finder window to dmgDisk
    set current view of dmgWindow to icon view
    set toolbar visible of dmgWindow to false
    set statusbar visible of dmgWindow to false
    set bounds of dmgWindow to {200, 120, 860, 520}
    set viewOptions to the icon view options of dmgWindow
    set arrangement of viewOptions to not arranged
    set icon size of viewOptions to 128
    set background picture of viewOptions to (POSIX file "${MOUNT_PT}/.background/background.png" as alias)
    repeat with positionAttempt from 1 to 3
        try
            set position of item "${APP_NAME}.app" of dmgDisk to {170, 190}
            set position of item "Applications" of dmgDisk to {490, 190}
            exit repeat
        on error positionError number positionErrorNumber
            if positionAttempt is 3 then error positionError number positionErrorNumber
            delay 1
            update dmgDisk without registering applications
        end try
    end repeat
    set hiddenItemX to 120
    repeat with hiddenItemName in {".background", ".DS_Store", ".fseventsd", ".Trashes", ".VolumeIcon.icns"}
        try
            set position of item (hiddenItemName as text) of dmgDisk to {hiddenItemX, 540}
        end try
        set hiddenItemX to hiddenItemX + 180
    end repeat
    close dmgWindow
    open dmgDisk
    update dmgDisk without registering applications
    delay 2
end tell
APPLESCRIPT
fi

if [[ -n "${ICON}" ]] && dmg_volume_icon_tools_available; then
    apply_dmg_volume_icon "${MOUNT_PT}" "${ICON}"
fi
sleep 2
dmg_image_detach "${DEVICE}"
TEMP_DMG_DEVICE=""
sleep 1

dmg_image_convert "${RW_IMAGE}" "${DMG}"
dmg_image_remove_rw "${RW_IMAGE}"
RW_IMAGE=""
if [[ -n "${ICON}" ]] && dmg_volume_icon_tools_available; then
    verify_dmg_volume_icon "${DMG}"
fi
echo "   DMG: ${DMG} ($(du -sh "${DMG}" | cut -f1))"

if [[ -n "${SIGN_IDENTITY}" ]]; then
    echo "   Signing DMG container..."
    codesign --force --sign "${SIGN_IDENTITY}" --timestamp --identifier "${BUNDLE_ID}.dmg" "${DMG}"
    codesign --verify --verbose=2 "${DMG}"
fi
fi # SKIP_DMG

# ── Step 7: Notarize (optional) ──────────────────────────────────────────────
if [[ "${NOTARIZE}" == true ]]; then
    echo "[7/9] Notarizing DMG (this may take several minutes)..."
    NOTARY_LOG="${OUTPUT_DIR}/notary.log"
    if [[ -n "${KEYCHAIN_PROFILE}" ]]; then
        xcrun notarytool submit "${DMG}" --keychain-profile "${KEYCHAIN_PROFILE}" --wait 2>&1 | tee "${NOTARY_LOG}"
    else
        NOTARY_KEY_FILE="$(mktemp /tmp/asodu_notary_key.XXXXXX.p8)"
        chmod 600 "${NOTARY_KEY_FILE}"
        print -r -- "${NOTARY_KEY}" > "${NOTARY_KEY_FILE}"
        xcrun notarytool submit "${DMG}" \
            --key "${NOTARY_KEY_FILE}" \
            --key-id "${NOTARY_KEY_ID}" \
            --issuer "${NOTARY_ISSUER}" \
            --wait 2>&1 | tee "${NOTARY_LOG}"
    fi
    if [[ ${pipestatus[1]} -ne 0 ]] || ! grep -q "status: Accepted" "${NOTARY_LOG}"; then
        fail "Notarization failed or was not accepted. Log: ${NOTARY_LOG}"
    fi
    echo "   ✅ Notarization accepted. Stapling ticket..."
    xcrun stapler staple "${DMG}"
    xcrun stapler validate "${DMG}"
    spctl --assess --type open --context context:primary-signature --verbose=2 "${DMG}" || \
        fail "Gatekeeper assessment failed for ${DMG}."
else
    echo "[7/9] Notarization skipped (pass --notarize to enable)."
fi

# ── Step 8: Publish (optional) ───────────────────────────────────────────────
if [[ "${PUBLISH}" == true ]]; then
    echo "[8/9] Publishing ${TAG} to ${ASODU_REPO}..."
    if [[ -n "${ASODU_RELEASE_NOTES_FILE:-}" ]]; then
        [[ -f "${ASODU_RELEASE_NOTES_FILE}" ]] || fail "Notes file not found: ${ASODU_RELEASE_NOTES_FILE}"
        NOTES_FILE="${ASODU_RELEASE_NOTES_FILE}"
    else
        NOTES_FILE="$(mktemp /tmp/asodu_release_notes.XXXXXX.md)"
        cat > "${NOTES_FILE}" <<NOTES
## AsoduPort ${VERSION} (build ${RELEASE_BUILD})

macOS app bundle and DMG produced by \`Scripts/release.zsh\`.
NOTES
    fi

    if [[ "${TAG_EXISTS}" == false ]]; then
        git tag -a "${TAG}" -m "AsoduPort ${VERSION} (build ${RELEASE_BUILD})"
        git push origin "refs/tags/${TAG}"
    else
        echo "   Keeping existing ${TAG} at ${head_sha}; no tag move is needed."
    fi

    if [[ "${RELEASE_EXISTS}" == true ]]; then
        gh release upload "${TAG}" "${DMG}" --repo "${ASODU_REPO}" --clobber
    else
        gh release create "${TAG}" "${DMG}" \
            --repo "${ASODU_REPO}" \
            --title "AsoduPort ${VERSION} (build ${RELEASE_BUILD})" \
            --notes-file "${NOTES_FILE}"
    fi

    asset_name="$(basename "${DMG}")"
    asset_state="$(gh release view "${TAG}" --repo "${ASODU_REPO}" --json assets \
        --jq ".assets[] | select(.name == \"${asset_name}\") | .state" | head -1)"
    [[ "${asset_state}" == "uploaded" ]] || \
        fail "Uploaded asset is not ready on ${TAG}: ${asset_name} (state=${asset_state:-missing})."
    echo "   ✅ GitHub release ${TAG} updated with ${asset_name}"
else
    echo "[8/9] Publish skipped (local-only run; pass --publish to release)."
fi

# ── Step 9: Collect artifacts ────────────────────────────────────────────────
echo "[9/9] Collecting artifacts in ${OUTPUT_DIR}..."
rm -rf "${OUTPUT_DIR}/${APP_NAME}.app"
cp -R "${APP}" "${OUTPUT_DIR}/"

RELEASE_SUCCEEDED=true
echo ""
echo "═══════════════════════════════════════════"
echo "  ✅ RELEASE PACKAGE COMPLETE"
echo "═══════════════════════════════════════════"
echo "  Version: ${VERSION} (build ${RELEASE_BUILD})"
echo "  App:     ${OUTPUT_DIR}/${APP_NAME}.app"
if [[ -n "${DMG}" && -f "${DMG}" ]]; then
    echo "  DMG:     ${DMG} ($(du -sh "${DMG}" | cut -f1))"
fi
if [[ "${PUBLISH}" == true ]]; then
    echo "  GitHub:  https://github.com/${ASODU_REPO}/releases/tag/${TAG}"
else
    echo "  Local only — nothing was tagged, pushed, or uploaded."
fi
echo "  Version seeds updated in gui/resources/ — review and commit them."
echo "═══════════════════════════════════════════"
