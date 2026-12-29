# ASODU Port

Native port of the **ASODU automated dispatch control system** (MS-DOS, 1995).
The original Borland C++, Turbo Vision, BGI, DOS interrupt, virtual-disk, and
Btrieve runtime dependencies are not required by the native applications.

The **primary demo is a native Rust + GPUI desktop application**. It shares the
C++20 processing and persistence runtime through a narrow C API; scaling,
setpoints, G10 accumulation, shift reports, and SQLite transactions are not
reimplemented in Rust. Auxiliary C++ tvision/SDL front ends remain available
for comparison with the earlier porting stages, but text/braille slides are not
the main presentation.

GPUI uses the same component direction as `mimiLLMConf`: title bar, sidebar,
cards, light/dark appearance, background polling, and portable platform
backends. The current verified target is macOS Apple Silicon; the platform
layer also has Linux and Windows backends, but those targets are not claimed as
verified here.

## Primary demo — native GPUI

- Five real color vector slides on warm old-paper background `#F2E8D5`.
- Authoritative G11 bars/lamps plus separately versioned, tag-driven demo
  motion overlays.
- Independent stochastic telemetry with realistic working ranges, not six
  synchronized sine waves and not recorded plant history.
- Live engineering trends, G8 raw/filtered/scaled values, active limits,
  explicit alarm state, G10 values, and finalized/imported shift reports.
- System UI font (`.SystemUIFont`), Light headings at 14–24 px, and stable
  channel cards. Monospace is retained only for numeric tables.
- SQLite persistence and a macOS `.app`/DMG release path with automatic
  four-component release versions and monotonic build numbers.

![GPUI overview with five live color vector slides](docs/img/gpui-overview.png)

### Controls

| Shortcut | Action |
|---|---|
| `Cmd+1…5` on macOS, `Ctrl+1…5` elsewhere | Overview, Slides, Trends, Processing, Reports |
| `Cmd+←/→` on macOS | Previous/next slide |
| `Ctrl+[` / `Ctrl+]` | Previous/next slide without macOS Mission Control shortcuts |
| Mouse | Sidebar pages, slide buttons, and overview slide selection |

The window title includes the current page and slide number. Telemetry polls at
10 Hz, persistence runs at 2 Hz, and a separate approximately 60 Hz motion tick
integrates animation phases. Animation does not increase the database write
rate.

## Color slides and animation contract

The canonical drawings remain strict **`asodu-vector-1` JSON** in
`data/slides/`. The Rust converter reads historical AutoCAD SLD only at
conversion time and also produces SVG documentation images. Neither GPUI nor
the C++ runtime parses SLD at runtime, and neither replaces the drawings with
text characters.

Dynamic presentation metadata lives separately in **`data/animations.json`**
(`asodu-animations-1`). This keeps converter output, legacy G11 mapping, and
new demo motion independent:

- `F-101` drives only reviewed feed-flow paths with explicit `[0,160]` ranges
  and verified arrow directions.
- `L-101` drives one explicitly assigned level region per slide with an
  explicit `[0,100]` demo range. Rectangular regions stay inside their vessel;
  R501 uses a scanline-clipped horizontal-capsule mask, so liquid cannot spill
  outside the rounded body.
- `M-101` and `M-102` are discrete run gates for explicitly assigned demo
  pumps. `V-101` controls only small vibration amplitude on an assigned pump;
  it is not treated as a rotor-speed measurement.
- Absorption-column bubbles are explicit synthetic demo overlays driven by
  `F-101` and pump gates. They are not represented as historical DOS
  animations or acquired legacy tags.
- Flow, rotor, and bubble phases integrate `dt * calibrated_rate`; noisy tag
  changes therefore do not jump particles backward or forward. Invalid data or
  `AL-01` freezes every demo overlay at the last valid snapshot and stops its
  render clock. Native polling/persistence errors do the same until a valid
  snapshot returns. Authoritative G11 alarm lamps may still blink separately.
- Rotor overlays render below the original vector lines, so they do not erase
  pipe connections. New overlays avoid existing and reserved G11 indicator
  rectangles.

These overlays are a modern demonstration layer, **not** a claim that the 1995
DOS program acquired these tags or animated these exact shapes. The historical
DOS update path updated analog bars/numeric arrows; authoritative G11 records
remain distinct from the new presentation metadata.

| Slide | Mapped G11 | Unmapped | Invalid | Demo motion |
|---|---:|---:|---:|---|
| MEL_01 | 8 | 0 | 0 | Reviewed flow path and clipped level |
| MEL_02 | 0 | 8 | 0 | Reviewed flow path and clipped level |
| MEL_03 | 0 | 4 | 0 | Flow, level, two gated rotors, bubbles |
| MEL_04 | 0 | 4 | 0 | Flow, capsule-clipped R501 level, seven gated rotors, bubbles |
| MEL_05 | 3 | 0 | 0 | Flow with downward turn, level, three gated rotors, bubbles |

Unmapped legacy keys are counted and left unmapped rather than being presented
as live acquisition data. Complete mapping of those keys remains future work.

### MEL_01 — Neutralization

![MEL_01 native GPUI color vector slide](docs/img/gpui-mel-01.png)

### MEL_02 — Concentration

![MEL_02 native GPUI color vector slide](docs/img/gpui-mel-02.png)

### MEL_03 — Absorption 1

![MEL_03 native GPUI color vector slide](docs/img/gpui-mel-03.png)

### MEL_04 — Absorption 2

![MEL_04 native GPUI slide with capsule-clipped R501 level](docs/img/gpui-mel-04.png)

### MEL_05 — Absorption 3

![MEL_05 native GPUI color vector slide](docs/img/gpui-mel-05.png)

All showcase images are application-window-only captures. No desktop,
social-network, messenger, or other private content is included.

## Independent telemetry and engineering trends

`src/emulator.cpp` generates raw ADC counts; `ProcessingEngine` remains the sole
G8 scaling owner. Each analog aggregate has its own seeded random stream,
control-loop ripple, fast Ornstein–Uhlenbeck process, slow baseline process,
measurement noise, and decaying disturbances. Event probability uses elapsed
`dt`, not frame count. The exact OU update keeps statistics independent of
frame rate.

The synthetic working points are approximately 75 °C, 4.1 bar, 120 flow units,
60 % level, 1.95 vibration units, and 46.9 auxiliary units after the canonical
G8 profiles. They are physically plausible demo values, **not measured
historical reactor data**. A native test checks repeatable streams, working
ranges after real G8 processing, dynamic variation, and pairwise correlation
between all six analog trends.

![Independent GPUI engineering trends](docs/img/gpui-trends.png)

## Processing, setpoints, and shift reports

The Processing page shows raw count, filtered count, G8 engineering value,
active limits, and validity/regulation/rate state for every channel. Reports
shows live G10 average/integral values and finalized/imported history. New
measured reports (`sample_count > 0`) are distinguished from imported C6 rows,
whose unknown counter remains zero.

![GPUI G8 processing and active setpoints](docs/img/gpui-processing.png)

![GPUI G10 values and shift reports](docs/img/gpui-reports.png)

## Auxiliary native front ends

The earlier C++20 applications remain in the common Xcode build:

- `asodu`: tvision TUI with independent trend/mimic/processing windows and
  persisted window geometry in `~/.asodu_layout`;
- `asodu-mimic`: SDL2 color-vector viewer with G11 indicators and window-only
  `--shot` captures.

They share `DemoRuntime` with GPUI through the native backend. They are useful
for comparing the porting stages, but GPUI is the primary demo and the SDL/TUI
images are not its showcase.

## Build and run

### Prerequisites

- Rust **1.101.0** through `rustup` (the repository pins it in
  `rust-toolchain.toml`);
- SQLite3 (the macOS system library is sufficient);
- Xcode, Apple Clang with C++20, and CMake for the auxiliary native targets;
- SDL2 (`brew install sdl2`) only for the auxiliary SDL viewer;
- `rsvg-convert` (`brew install librsvg`) for DMG background/icon generation.

Use the pinned toolchain explicitly; the default Homebrew Cargo may be older:

```bash
rustup run 1.101.0 cargo build -p asodu-gpui
rustup run 1.101.0 cargo test -p asodu-gpui
```

Run GPUI against a temporary database copy:

```bash
cp data/asodu.db /tmp/asodu-gpui.db
ASODU_DB=/tmp/asodu-gpui.db ./target/debug/asodu-gpui
```

`ASODU_DATA_DIR` overrides the read-only resource directory. Without it, the
app finds app-bundle resources, then a development `data/` directory by walking
up from the executable; no compile-time checkout path is required. Direct
development launches **require** `ASODU_DB` to name a writable copy; the
packaged launcher sets it to the Application Support database automatically.
Neither canonical nor bundled seed databases are default writable targets.

### Auxiliary Xcode/C++ build

After changing `CMakeLists.txt`, regenerate and build with:

```bash
cmake -G Xcode -B build-xcode
cmake --build build-xcode --parallel 12
open build-xcode/AsoduPort.xcodeproj
```

Binaries are written to `build-xcode/Debug/`:

```bash
cp data/asodu.db /tmp/asodu-tui.db
ASODU_DB=/tmp/asodu-tui.db ./build-xcode/Debug/asodu --full
cp data/asodu.db /tmp/asodu-mimic.db
ASODU_DB=/tmp/asodu-mimic.db ./build-xcode/Debug/asodu-mimic \
  --slide 1 --seconds 8 --shot /tmp/asodu-mel-01.bmp
```

The tvision application requires a real terminal, not a headless pty. TUI
controls include `Alt+S`, `Alt+T`, `Alt+M`, `F10`, and `Alt+X`. SDL keys **1–5**
switch slides and **Esc/Q** quits.

## macOS app and DMG automation

`Scripts/release.zsh` follows the `mimiNavigator` release conventions adapted
to this Rust workspace:

- four-component RELEASE versions with carry at 9 (`0.1.0.9 → 0.1.1.0`);
- a monotonic build counter protected by `zsystem flock` in the git common
  directory;
- version/date stamps with restoration on failure;
- a real `.app` with read-only bundled resources and a first-run user database
  in `~/Library/Application Support/ASODU Port/`;
- ad-hoc or Developer ID signing, hardened runtime, optional notarization;
- compressed UDZO DMG with Applications symlink, old-paper background, and
  volume icon;
- one-command GitHub publishing and a manual `workflow_dispatch` workflow.

```bash
zsh Scripts/test_release_automation.zsh
zsh Scripts/release.zsh --allow-dirty       # local only
zsh Scripts/publish_release.zsh             # sign, tag, and upload to GitHub
```

`publish_release.zsh` automatically selects a single available Developer ID
identity and its team, then runs the complete build/tag/upload pipeline. It
requires a clean `main` and authenticated `gh`; ambiguous identities fail until
`ASODU_SIGN_IDENTITY` and `ASODU_TEAM_ID` are set explicitly. Notarization is
separate and still requires `--notarize` plus its credentials.

Local packaging with `release.zsh` is the default: nothing is tagged, pushed,
or uploaded without `--publish`. Cargo keeps valid three-component SemVer; the
four-component RELEASE version lives in `gui/resources/release_version.asc`,
release tags, and `Info.plist`. CI fetches full tag history and requires an
explicit positive
build floor for publishing because runner-local counters are ephemeral. See
**[docs/release.md](docs/release.md)** for signing, notary credentials, headless
DMG creation, CI inputs, and the complete version/build contract.

## Scripts reference

All automation lives in `Scripts/` as ZSH scripts. They fall into three
groups: **version/build stamping**, **app/DMG packaging**, and **verification**.
Every script is idempotent and safe to re-run; none of them writes to the
canonical `data/asodu.db`.

### Version and build stamping

| Script | What it does |
|---|---|
| `next_release_version.zsh` | Prints the next four-component RELEASE version. With no argument it reads the highest `v[0-9]*` git tag (or the `gui/resources/release_version.asc` seed when no tag exists) and increments with carry at 9: `0.1.0.9 → 0.1.1.0`, `0.9.9.9 → 1.0.0.0`. An explicit argument (with or without a leading `v`) overrides detection. Three-component input is normalized to four. |
| `reserve_release_build.zsh` | Reserves the next monotonic build number. The counter lives in the git common directory (`.git/asodu-release-build`), so it survives stamp restores and is shared across linked worktrees. `gui/resources/release_build.asc` acts as a seed floor for fresh clones. `ASODU_RELEASE_BUILD` (or legacy `RELEASE_BUILD`) sets an explicit floor — a higher value wins, a lower one is ignored. Access is serialized with `zsystem flock`, so concurrent reserves are unique and consecutive. |
| `refreshVersionFile.zsh` | Writes the four version stamp files into `gui/resources/`: `release_version.asc` (four-component version), `release_build.asc` (build number), `curr_version.asc` (human-readable `version (build N) — date` stamp, no hostname), and `release_date.asc` (`YYYY.MM.DD`). Requires `RELEASE_VERSION` and `RELEASE_BUILD` environment variables; validates both before writing. |
| `stamp_version.zsh` | Thin wrapper that delegates to `refreshVersionFile.zsh`. Exists so callers have a stable, intention-revealing name. |

### App and DMG packaging

| Script | What it does |
|---|---|
| `release.zsh` | The main packaging driver. Runs nine steps: (1) determine version, (2) reserve build + stamp version files, (3) `cargo build --release -p asodu-gpui`, (4) stage the `.app` bundle (binary, launcher, `Info.plist`, icon, read-only `data/` copies), (5) code-sign (Developer ID or ad-hoc), (6) create a compressed UDZO DMG with Applications symlink, background, and volume icon, (7) optionally notarize via `notarytool`, (8) optionally tag/push/publish to GitHub, (9) collect artifacts into `build/release/`. Default is **local only** — nothing is tagged, pushed, or uploaded without `--publish`. Backs up version stamps before stamping and restores them on failure. |
| `publish_release.zsh` | One-command publishing wrapper. Auto-selects the single available `Developer ID Application` identity from the keychain, extracts the team ID from the identity name, then `exec`s `release.zsh --publish "$@"`. Fails fast when zero or multiple identities are found — set `ASODU_SIGN_IDENTITY` and `ASODU_TEAM_ID` explicitly to override. Notarization is never implied; `--notarize` still requires its own credentials. |
| `generate_launcher.zsh` | Writes the macOS app launcher shell script into the bundle at `Contents/MacOS/<AppName>`. The launcher sets `ASODU_DATA_DIR` to the read-only `Contents/Resources/data`, sets `ASODU_DB` to `~/Library/Application Support/ASODU Port/asodu.db`, and on first launch atomically seeds the user DB from the bundled copy (via `zsystem flock` + no-clobber hard link, so concurrent first launches and interrupted copies are safe). Rejects `ASODU_DB` overrides that point inside the app bundle, contain `.`/`..`, are relative, or alias the bundled seed via symlink/hardlink. |
| `generate_app_icon.zsh` | Renders `gui/assets/asodu.svg` into an `.icns` file (16/32/128/256/512 px plus `@2x` variants via `rsvg-convert` + `iconutil`). Best-effort: exits 0 with a warning when tools or the source SVG are missing, so local packaging continues without a custom icon. Used for both the app bundle icon and the DMG volume icon. |
| `generate_dmg_background.zsh` | Renders `Scripts/dmg_background.svg` (the tracked vector original) into a 660×400 PNG for the DMG Finder window background. Default output is `build/release/dmg_background.png` (git-ignored). Requires `rsvg-convert`. |
| `dmg_image_commands.zsh` | **Sourced library** (not executed directly) providing DMG helper functions: `dmg_image_select_backend` (picks `diskutil image` on macOS versions that support UDSB/UDZO, else falls back to `hdiutil`), `dmg_image_create_rw`, `dmg_image_attach`, `dmg_image_detach`, `dmg_image_convert` (to compressed UDZO), `dmg_image_remove_rw`, and volume-icon helpers `apply_dmg_volume_icon` / `verify_dmg_volume_icon` / `dmg_volume_icon_tools_available` (using `SetFile`/`GetFileInfo`). |
| `dmg_background.svg` | Tracked vector source for the DMG Finder background (old-paper style, 660×400). Not a script — consumed by `generate_dmg_background.zsh`. |

### Verification

| Script | What it does |
|---|---|
| `verify_release_bundle.zsh` | Validates a staged `.app` bundle: `Info.plist` lints and its `CFBundleShortVersionString`/`CFBundleVersion` match the expected version/build; launcher and binary exist, are executable, and the binary is Mach-O; the launcher sets `ASODU_DATA_DIR`/`ASODU_DB` and seeds from the bundled DB; exactly five `asodu-vector-1` slide JSONs and one `asodu-animations-1` file are staged and (with `ASODU_SOURCE_DIR` set) byte-identical to the source; no bundle file or binary linkage references the source checkout. Called by `release.zsh` at step 4; also usable standalone. |
| `test_release_automation.zsh` | Self-contained test suite for the release scripts. Creates a throwaway git repo under `/tmp`, copies the version/build/launcher scripts into it, and runs ~50 assertions covering: version carry at every digit, default version selection (seed vs. tag), stamp file contents, build-number monotonicity (seed floor, explicit floor, counter survival, corrupt-file rejection), concurrent build reserves, launcher behavior (first-launch seeding, second-launch preservation, bundle-escape rejection, concurrent first launches), publish-wrapper identity auto-detection and ambiguity rejection, and partial-backup failure safety. The real checkout and canonical data are never touched. |

### Building the app with the scripts

**Prerequisites** (once): Rust 1.101.0 via `rustup`, Xcode Command Line Tools,
`rsvg-convert` (`brew install librsvg`) for icon/DMG background rendering.

**Development build** (no scripts needed):

```bash
rustup run 1.101.0 cargo build -p asodu-gpui
cp data/asodu.db /tmp/asodu-gpui.db
ASODU_DB=/tmp/asodu-gpui.db ./target/debug/asodu-gpui
```

**Packaged `.app` + DMG** (local, nothing leaves the machine):

```bash
# 1. Verify the release scripts themselves (optional, ~seconds):
zsh Scripts/test_release_automation.zsh

# 2. Build, stage, sign (ad-hoc), and pack the DMG:
zsh Scripts/release.zsh --allow-dirty     # omit --allow-dirty on a clean tree

# Artifacts land in build/release/:
#   AsoduPort.app          — double-clickable app bundle
#   AsoduPort-<version>.dmg — distributable disk image
```

`release.zsh` automatically computes the next version and reserves the next
build number. To pin them explicitly:

```bash
zsh Scripts/release.zsh 0.1.2.0 --allow-dirty
ASODU_RELEASE_BUILD=42 zsh Scripts/release.zsh --allow-dirty
```

**Publishing to GitHub** (requires a clean `main`, `gh auth login`, and a
Developer ID certificate):

```bash
zsh Scripts/publish_release.zsh              # auto-detects signing identity
zsh Scripts/publish_release.zsh --notarize   # also submits to Apple notarytool
```

**Individual steps** (for debugging or custom pipelines):

```bash
# What version would be next?
zsh Scripts/next_release_version.zsh

# What build number would be reserved?
zsh Scripts/reserve_release_build.zsh

# Stamp version files manually:
RELEASE_VERSION=0.1.2.0 RELEASE_BUILD=42 zsh Scripts/stamp_version.zsh

# Validate an already-staged .app:
ASODU_SOURCE_DIR="$PWD" zsh Scripts/verify_release_bundle.zsh \
  build/release/AsoduPort.app 0.1.2.0 42

# Regenerate just the icon or DMG background:
zsh Scripts/generate_app_icon.zsh /tmp/AppIcon.icns
zsh Scripts/generate_dmg_background.zsh /tmp/dmg_bg.png
```

See **[docs/release.md](docs/release.md)** for the complete environment
variable reference (`ASODU_SIGN_IDENTITY`, `ASODU_TEAM_ID`,
`ASODU_KEYCHAIN_PROFILE`, `ASODU_NOTARY_KEY`, `ASODU_RELEASE_CI`,
`ASODU_RELEASE_SKIP_DMG`, `ASODU_RELEASE_SKIP_FINDER`, and others), signing and
notarization setup, headless DMG creation, and the CI workflow contract.

## SQLite and authoritative migration

Btrieve was a record-oriented navigational DBMS with indexes, not an object
database. The native port uses embedded **SQLite**, with no resident component
or external process.

`data/asodu.db` is schema **version 3** and contains:

- all **5101** authoritative source records in `legacy_records`, including
  source file, record index, length, raw BLOB, and SHA-256;
- typed dictionary, configuration, and runtime tables derived from packed
  16-bit layouts;
- native `tags`, `current_values`, and `archive_values` tables;
- editable `processing_profiles`, `computed_profiles`, `processing_samples`,
  `shift_schedule`, `processing_settings`, and `shift_reports` tables;
- with `--demo`, **9 demo tags, 6 initial current values, 1200 initial archive
  values**, 6 G8 profiles, 5 G10 profiles, 5 shift slots, and 52 imported
  historical shift reports.

The sixth analog tag, `X-101` (`0104001D`), supplies the real base channel for
R-105 and closes the formerly unmapped MEL_01 G11 element. Demo tag names and
legacy-key mappings are explicit and editable; they are not claims that the
invented `T-101`/`P-101` names existed in 1995.

The importer is modular and preserves the old DB on failures before the
canonical DB commit. `--demo` preflight requires all six analog G8 profiles,
five G10 definitions, and a valid non-empty G1 schedule before touching the
destination. Resolved/hard-link/case aliases are rejected for destinations,
reports, the schema, BUTIL exports, and FCR inputs. Existing WAL, SHM, or
journal sidecars fail closed until the old DB is closed and checkpointed. The report is fully written before the DB commit; a later report
rename failure is returned as an explicit warning rather than a misleading
failed migration status.

See [docs/migration.md](docs/migration.md) for the external BUTIL export
procedure, exact import command, layout corrections, and verification queries;
[docs/data-model.md](docs/data-model.md) for the record model; and
[docs/vector-format.md](docs/vector-format.md) for the JSON/SVG contract.

## Processing contract (schema v3)

### G8 scaling and setpoints

`src/processing.cpp` implements the two branches found in legacy
`TAsodu::Obtain_Signal()`; it does not invent a generic linear conversion.
For filtered raw value `F` after the legacy lower clamp `F = max(F, lbk)`:

```text
hbk != 0:
  zn = lbk - hbk
  Y  = (lbk*hbe - hbk*lbe + (lbe-hbe)*F) / zn

hbk == 0:
  Y  = lbe + F*(bkb + F*(bkc + F*bkd)) + bke*sqrt(F)
```

The native filter is `k_ftr*raw + (1-k_ftr)*previous`, matching the legacy
coefficient direction (`k_ftr=1` is pass-through), with the first sample
initializing history. The DOS code applied this weighting inside its ADC
attempt loop; the hardware-free demo applies it to successive emulator samples.
That is an explicit modernization, not cycle-identical acquisition. Zero spans
(`abs(zn) < 0.0001`), negative square-root input, and non-finite results are
processing errors and are never stored as valid NaN samples.

Active validity/regulation/rate limits are nullable and editable in
`processing_profiles`; NULL means unset, not zero. Legacy LBC/HBC/LRB/HRB/LSB/HSB
values and configured flags remain separate audit data. Legacy L-101 `hbc=9`
is therefore not silently activated. Active demo regulation ranges are T-101
60..85, P-101 3..5.5, F-101 80..160, L-101 40..80, V-101 0..4, and X-101 35..60.

### G10 computed values and shift reports

The migrated G10 flags use `0x80` connected, `0x40` averaging, `0x08`
integration, and `0x04` archive. Averaging wins when both averaging and
integration bits are present. Integration adds `baseValue*deltaSeconds/3600`.
The legacy `countMax` counter is preserved, including skip/process alternation
when `countMax=1`. Raw/filter updates remain frame-smooth, while G10/shift
accumulation uses a fixed 0.5-second tick so view frame rate does not change
report counters.

| Report | Legacy key | Base | Mode | Flags | Archive depth |
|---|---|---|---|---:|---:|
| R-101 | `01040021` | F-101 | average | 208 | 0 |
| R-102 | `01040022` | F-101 | integral | 156 | 0 |
| R-103 | `01040023` | L-101 | integral | 156 | 10 |
| R-104 | `01040024` | V-101 | average | 196 | 1 |
| R-105 | `01040025` | X-101 | average (average wins) | 244 | 10 |

`archive_enabled`, `archive_max`, and `archive_depth` are imported G10
**configuration metadata only**; computed/C5 archive writing is not implemented
yet. Analog `archive_values`, live G10 accumulation, and finalized/imported
shift reports are implemented and tested separately.

The deterministic demo clock is `1995-03-01 15:08:00 UTC +
simulationSeconds*60`. G1 supplies five five-minute shifts from 15:10 through
15:35 and 60-day retention. Normal and overnight intervals are supported;
`start == end` means no shift. Reports finalize on transitions, upsert by
report/date/shift, and are pruned by the retention cutoff. Historical C6 years
use an explicit pivot (70–99 → 1900s, 00–69 → 2000s); unknown sample counts
remain zero. Runtime writes and tests use copied DBs, never the canonical file
as a write fixture.

## Responsibility zones

| Zone | Files | Responsibility |
|---|---|---|
| Binary primitives | `tools/asodu_migration/binary.py` | Packed little-endian values, CP866 text, keys |
| Legacy layouts | `tools/asodu_migration/layouts.py` | Byte-offset-to-typed-record definitions |
| External export | `tools/asodu_migration/butil.py` | BUTIL `-SAVE` and FCR readers only |
| Demo mapping | `tools/asodu_migration/demo.py` | Explicit demo tags and history seed |
| Processing migration | `tools/asodu_migration/processing.py` | G8/G10/G1 profiles, settings, C6 import |
| Migration service | `tools/asodu_migration/service.py` | Transactions, temporary files, report policy |
| Channel DTO | `src/channel.h` | Shared channel config and raw/filtered/value/alarm state |
| Raw simulation | `src/emulator.h/.cpp` | Validated independent stochastic raw-count sources |
| Processing domain | `src/processing.h/.cpp` | G8, setpoints, G10, shift transitions |
| Shared composition | `src/demo_runtime.h/.cpp` | One advance/persist pipeline for every front end |
| Native persistence | `src/*repository.h/.cpp`, `src/database.*` | SQLite lifetime, repositories, transactions |
| Legacy/mimic mapping | `src/legacy_repository.*`, `src/mimic_model.*` | G11 keys/coordinates and BGI Y-down → slide Y-up |
| C FFI/backend | `src/ffi/*`, `src/gui_backend.*`, `gui/src/ffi.rs` | Narrow owned C API and safe Rust DTO wrapper |
| GPUI application | `gui/src/app.rs`, `gui/src/theme.rs` | Pages, polling, motion tick, focus, stable cards |
| Vector/animation data | `gui/src/slides.rs`, `gui/src/animation.rs`, `data/animations.json` | Strict loaders, validation, geometry, phase integration |
| GPUI rendering | `gui/src/render.rs` | Vector slides, clipped levels, flow, rotors, bubbles, trends |
| Resource lookup | `gui/src/resources.rs` | Environment, app-bundle, and development resource paths |
| Auxiliary rendering | `src/gui/*`, `src/main.cpp`, `src/graph.*`, `src/mimic.*` | SDL/TUI comparison front ends |
| Release automation | `Scripts/*.zsh`, `.github/workflows/release.yml` | Version/build stamps, app/DMG, signing, explicit publish |

## Porting stages

```text
format analysis
→ UTF-8 conversion and English translation
→ emulator and native TUI
→ trends and window management
→ legacy SLD analysis
→ JSON vector + SVG conversion
→ authoritative BUTIL export
→ SQLite schema and 5101-record migration
→ native SQLite/vector integration
→ raw-count G8 processing, setpoints, G10 reports, and shift persistence
→ shared C++ runtime and auxiliary TUI/SDL views
→ Rust/GPUI primary GUI through the C FFI
→ independent stochastic telemetry and dt-integrated vector animation
→ portable resources, macOS app/DMG automation, and release versioning
→ build, runtime, screenshot, migration, and packaging verification
```

Completed stages include the authoritative migration, native processing and
report repositories, strict vector loading, real G11 coordinate conversion,
GPUI pages, independent per-channel simulation, clipped tag-driven animation,
and local app/DMG packaging. Historical Russian slide vector text/data may be
retained; new UI, comments, and documentation are English (US), UTF-8.

Remaining functional work:

- [ ] Replace explicit demo fallbacks with a reviewed mapping for every legacy
  G11 key; preserve unmapped-key reporting during that work.
- [ ] Add detached GPUI trend/mimic/processing windows and persisted window
  bounds. The auxiliary TUI already has independent windows/layout persistence;
  GPUI parity is not claimed yet.
- [ ] Port any still-needed reporting and tuning behavior from `as_curr.cpp`,
  `as_tune.cpp`, and `asgenrep.cpp`.
- [ ] Implement computed/C5 archive counters and depth handling. The current
  UI labels these fields as imported configuration only.
- [ ] Align the auxiliary C++ and GPUI malformed-vector rejection rules beyond
  their shared format, geometry, and color-range checks.
- [ ] Verify Linux and Windows GPUI builds in CI; only macOS is verified here.
- [ ] Treat DOS assembler/hardware acquisition as functionally replaced by the
  emulator, not as code to translate literally.

## Verification

```bash
./build-xcode/Debug/asodu-core-tests
PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover \
  -s tests -p 'test_*.py' -v
rustup run 1.101.0 cargo fmt --all -- --check
rustup run 1.101.0 cargo clippy -p asodu-gpui --all-targets -- -D warnings
rustup run 1.101.0 cargo test -p asodu-gpui
rustup run 1.101.0 cargo test -p sld2svg
zsh Scripts/test_release_automation.zsh
```

Native tests cover vector parsing, channel validation, independent emulator
streams and correlation, both G8 branches, asymmetric legacy filter weighting,
filter/clamp/error boundaries, discrete fail-safe alarms, setpoints, rate
alarms, G10 precedence/integration/throttling, overnight shifts, repositories,
FFI boundaries, schema/initialization rollback, and cross-repository
persist rollback/retry on temporary DBs. Rust tests cover strict
slide/animation loaders, capsule boundaries, frozen render clock/snapshot
behavior, complete FFI report history, and resource lookup. Release fixtures
cover version carry, monotonic/concurrent build reservation, hostname-free
stamps, partial-backup failures, launcher aliases and concurrent first launch,
and bundle checks. GUI captures use fresh
temporary DBs and application-window-only `CGWindowID` capture.

## Repository map

- `gui/` — primary Rust/GPUI application, FFI, rendering, resources, and assets.
- `src/` — shared C++20 domain, persistence, vector, FFI, and auxiliary front ends.
- `data/schema.sql` — versioned SQLite schema.
- `data/asodu.db` — migrated canonical demo database.
- `data/migration-report.json` — counts, hashes, FCR checks, and demo row counts.
- `data/slides/` — canonical runtime JSON and generated SVG vector assets.
- `data/animations.json` — separate versioned demo-motion contract.
- `legacy/` — UTF-8 historical source reference; not linked into native targets.
- `legacy/data/` — original SLD files used only as converter input.
- `tools/sld2svg/` — Rust SLD → SVG/JSON converter.
- `tools/asodu_migration/` — modular authoritative importer.
- `Scripts/` — ZSH version/build/app/DMG/release automation.
- `.github/workflows/release.yml` — manual DMG artifact/publish workflow.
- `tests/` — native core, Rust, Python migration, and release fixture tests.
- `docs/` — migration, data model, vector format, release guide, and safe images.

DOS executables, `btrieve.exe`, Btrieve `.btr/.pre` databases, Borland project
files, and BGI binary driver/font artifacts are intentionally not stored in the
repository. Original files outside the repository remain reference/export
material only.
