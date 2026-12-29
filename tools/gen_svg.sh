#!/bin/sh
# Build the Rust converter and render every legacy slide to modern SVG + JSON.
# Invoked by the common CMake build (`sld-svg`) or manually.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cargo build --release --manifest-path "$ROOT/tools/sld2svg/Cargo.toml"
BIN="$ROOT/tools/sld2svg/target/release/sld2svg"
mkdir -p "$ROOT/data/slides" "$ROOT/docs/img/slides"
for n in 01 02 03 04 05; do
    "$BIN" "$ROOT/legacy/data/mel_$n.sld" \
        "$ROOT/data/slides/mel_$n.svg" "$ROOT/data/slides/mel_$n.json"
    cp "$ROOT/data/slides/mel_$n.svg" "$ROOT/docs/img/slides/mel_$n.svg"
done
