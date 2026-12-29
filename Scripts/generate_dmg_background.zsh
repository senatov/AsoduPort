#!/bin/zsh
# MARK: - generate_dmg_background.zsh
# Renders the Finder DMG background from its vector source.
# Usage: zsh Scripts/generate_dmg_background.zsh [output.png]
# Default output: build/release/dmg_background.png (build/ is git-ignored, so
# generating the raster never dirties the working tree). The vector source
# Scripts/dmg_background.svg is the tracked original.

set -eo pipefail

SCRIPT_DIR="${0:A:h}"
PROJECT_DIR="${SCRIPT_DIR:h}"
SOURCE="${SCRIPT_DIR}/dmg_background.svg"
OUTPUT="${1:-${ASODU_DMG_BACKGROUND:-${PROJECT_DIR}/build/release/dmg_background.png}}"

if ! command -v rsvg-convert >/dev/null 2>&1; then
    echo "❌ rsvg-convert is required to generate the DMG background (brew install librsvg)" >&2
    exit 1
fi

mkdir -p "${OUTPUT:h}"
rsvg-convert --width 660 --height 400 "${SOURCE}" --output "${OUTPUT}"
echo "✅ DMG background: ${OUTPUT} (660x400)"
