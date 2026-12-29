#!/bin/zsh
# MARK: - generate_app_icon.zsh
# Renders gui/assets/asodu.svg into an .icns for the app bundle and the DMG
# volume icon. Usage: zsh Scripts/generate_app_icon.zsh <output.icns>
# Best-effort helper: exits 0 with a warning (and no output file) when the
# required tools (rsvg-convert, iconutil) are unavailable, so local packaging
# can continue without a custom icon.

set -eo pipefail

SCRIPT_DIR="${0:A:h}"
PROJECT_DIR="${SCRIPT_DIR:h}"
SOURCE="${ASODU_APP_ICON_SVG:-${PROJECT_DIR}/gui/assets/asodu.svg}"
OUTPUT="${1:?usage: zsh Scripts/generate_app_icon.zsh <output.icns>}"

if [[ ! -f "${SOURCE}" ]]; then
    echo "⚠️  App icon source not found: ${SOURCE} — skipping icon" >&2
    exit 0
fi
if ! command -v rsvg-convert >/dev/null 2>&1 || ! command -v iconutil >/dev/null 2>&1; then
    echo "⚠️  rsvg-convert/iconutil unavailable — skipping icon generation" >&2
    exit 0
fi

work="$(mktemp -d /tmp/asodu_icon.XXXXXX)"
trap 'rm -rf "${work}"' EXIT
iconset="${work}/AsoduIcon.iconset"
mkdir -p "${iconset}"

# iconutil expects exactly these filenames (each size plus its @2x variant).
sizes=(16 32 128 256 512)
for size in ${sizes}; do
    rsvg-convert --width ${size} --height ${size} "${SOURCE}" --output "${iconset}/icon_${size}x${size}.png"
    rsvg-convert --width $((size * 2)) --height $((size * 2)) "${SOURCE}" --output "${iconset}/icon_${size}x${size}@2x.png"
done

mkdir -p "${OUTPUT:h}"
iconutil --convert icns --output "${OUTPUT}" "${iconset}"
echo "✅ App icon: ${OUTPUT}"
