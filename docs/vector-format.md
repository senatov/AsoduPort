# Vector slide format

## Roles of the formats

- **SLD** is the historical AutoCAD Slide level-2 input. The five files in
  `legacy/data/` are retained only as converter input and historical reference.
- **`asodu-vector-1` JSON** is the native C++ runtime format in `data/slides/`.
- **SVG** is the generated documentation/vector interchange representation in
  `data/slides/` and `docs/img/slides/`.

The native applications do not read SLD and do not require AutoCAD, BGI, or a
DOS graphics driver.

## Conversion

The dependency-free Rust converter is built as part of the common CMake build:

```bash
cargo build --release --manifest-path tools/sld2svg/Cargo.toml
tools/sld2svg/target/release/sld2svg \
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

SVG and SDL use the warm old-paper background `#F2E8D5` (`rgb(242,232,213)`).
The original BGI hue indexes and palette remaps are retained where practical;
light neutral ink is darkened for readability on paper. Animated signal colors
are semantic renderer colors, not additional colors claimed to exist in the
original SLD records.
