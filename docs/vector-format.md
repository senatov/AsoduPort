# Vector slide format

## Roles of the formats

- **SLD** is the historical AutoCAD Slide level-2 input. The five files in
  `legacy/data/` are retained only as converter input and historical reference.
- **`asodu-vector-1` JSON** is the native C++ runtime format in `data/slides/`.
- **SVG** is the generated documentation/vector interchange representation in
  `data/slides/` and `docs/img/slides/`.
- **`asodu-animations-1` JSON** is the separate GPUI demo-motion contract in
  `data/animations.json`; it does not alter the canonical vector drawings.

The native applications do not read SLD and do not require AutoCAD, BGI, or a
DOS graphics driver. GPUI is the primary renderer; SDL is an auxiliary
comparison frontend.

## Conversion

The dependency-free Rust converter is built as part of the common CMake build:

```bash
rustup run 1.101.0 cargo build --release -p sld2svg
./target/release/sld2svg \
  legacy/data/mel_01.sld \
  data/slides/mel_01.svg \
  data/slides/mel_01.json
```

Or regenerate all five JSON/SVG pairs and the documentation SVG copies:

```bash
sh tools/gen_svg.sh
```

The converter uses checked slice bounds and returns errors for malformed input
instead of panicking. Invalid headers, unsupported levels, invalid dimensions,
unknown record kinds, and truncated records are reported on stderr with a
nonzero exit status.

## JSON contract

A minimal document has this shape:

```json
{
  "format": "asodu-vector-1",
  "width": 572,
  "height": 414,
  "lines": [
    {"x0": 10, "y0": 20, "x1": 30, "y1": 40, "color": 8}
  ],
  "polygons": [
    {"color": 7, "points": [[10, 20], [30, 20], [30, 40]]}
  ]
}
```

Rules enforced by `src/slide.cpp`:

- `format` must be exactly `asodu-vector-1`.
- `width` and `height` must be positive integers.
- `lines` and `polygons` must be arrays of objects with the required fields.
- Coordinates and colors must be finite JSON numbers with integer values;
  colors must be in `0..255`.
- Every polygon point must be a two-element integer array.
- Duplicate object keys, wrong types, malformed strings, invalid Unicode
  surrogate pairs, trailing commas, and trailing non-whitespace data are
  rejected.
- Nesting is bounded to avoid unbounded recursive parser input.

The GPUI loader independently enforces the same format, dimensions, and
`0..255` color range, rejects unknown object fields and trailing JSON, requires
non-empty geometry, and rejects polygons with fewer than two points. The
auxiliary C++ loader is currently more lenient about unknown fields and
empty/degenerate geometry; aligning those malformed-input rules remains future
work. Canonical assets pass both loaders.

`Slide::load()` parses into a temporary value and assigns it only after the
whole document succeeds. A failed load therefore leaves the previously loaded
slide unchanged.

Slide coordinates use the logical SLD convention: **Y grows upward**. SVG uses
an equivalent vertical flip in its group transform. G11 animation coordinates
are a separate legacy BGI screen space (640×480, Y down); `mimic_model.cpp`
converts them with `slideY = slideHeight - scaledBgiY` before rendering.

## Generated assets

| Slide | Dimensions | Lines | Polygons |
|---|---:|---:|---:|
| MEL_01 | 572×414 | 1047 | 215 |
| MEL_02 | 572×414 | 1002 | 212 |
| MEL_03 | 572×414 | 802 | 236 |
| MEL_04 | 572×430 | 1311 | 435 |
| MEL_05 | 572×414 | 792 | 253 |

`asodu-core-tests` loads every file and checks these counts, then verifies that
malformed and trailing JSON cannot partially replace a loaded slide.

## Presentation

SVG, SDL, and GPUI use the warm old-paper background `#F2E8D5`
(`rgb(242,232,213)`). The original BGI hue indexes and palette remaps are
retained where practical; light neutral ink is darkened for readability on
paper. Animated signal colors are semantic renderer colors, not additional
colors claimed to exist in the original SLD records.

## Demo animation overlay format

`data/animations.json` has format `asodu-animations-1` and one entry per
canonical slide, in `mel_01.json` through `mel_05.json` order. Unknown fields,
unknown tag codes, non-discrete gates, invalid ranges, out-of-bounds geometry,
and invalid dynamics are rejected before the application starts.

```json
{
  "format": "asodu-animations-1",
  "slides": [
    {
      "slide": "mel_04.json",
      "flows": [
        {
          "channel": "F-101",
          "gate": "M-101",
          "points": [[142.0, 150.5], [281.0, 150.5]],
          "speed": 36.0,
          "particles": 5,
          "phase": 0.2,
          "range": [0.0, 160.0]
        }
      ],
      "levels": [
        {
          "channel": "L-101",
          "rect": [73, 59, 75, 30],
          "range": [0.0, 100.0],
          "shape": "horizontal_capsule"
        }
      ],
      "rotors": [],
      "bubbles": []
    }
  ]
}
```

Coordinates are slide-local and **Y grows upward**, exactly as in
`asodu-vector-1`; no second G11 vertical flip is applied. `rect` is
`[x, y, width, height]` in lower-left-based coordinates. Flow points may be
fractional and follow reviewed pipe centerlines and arrow directions.

The overlay types have separate responsibilities:

- `flows`: polyline particles with a tag range, optional discrete gate, speed,
  particle count, and initial phase. Only reviewed feed paths are assigned to
  `F-101`; arbitrary red pipes are not generic flow evidence.
- `levels`: one explicitly assigned region per slide with a physical demo
  range. `rectangle` uses a contained rectangle; `horizontal_capsule` computes
  scanline cross-sections so every fill point stays inside the rounded body.
- `rotors`: discrete run channel/gate, center, radius, blade count, speed, and
  phase. Optional `vibration` has its own tag and range and controls only small
  amplitude; it does not redefine vibration as rotational speed.
- `bubbles`: explicit synthetic absorption-column overlays with tag range,
  gate, count, speed, radius, and phase. They are not claimed as historical DOS
  behavior or acquired legacy tags.

`SlideMotionState` integrates flow distance, rotor angle, and bubble travel
using `dt * calibrated_rate`. Tag noise therefore cannot multiply absolute
time and jump a particle to a new position. Missing/invalid channels and the
`AL-01` emergency loop stop phase advancement and the overlay render clock;
levels, bubbles, rotors, and flow render the last valid cached snapshot.
Native polling/persistence errors also suspend the motion tick until a valid
snapshot returns, without a recovery time jump. G11 alarm-lamp blinking is
separate authoritative indication. The approximately
60 Hz motion tick is independent of the 10 Hz telemetry poll and 2 Hz
persistence rate.

The overlay renderer draws levels, bubbles, and rotors below static vector
lines, and flow particles above pipes. Existing and reserved G11 indicator
rectangles are avoided. These rules make the new presentation safe without
misrepresenting it as authoritative legacy acquisition.
