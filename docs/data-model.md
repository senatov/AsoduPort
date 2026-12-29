# ASODU data model

Reference of the ASODU database structures, reorganized for porters.
Source: [`legacy/docs/manual_b.txt`](../legacy/docs/manual_b.txt) — the original
1995 manual, transcoded to UTF-8 and translated to English.
Target of the native port: **SQLite schema version 3**. Typed tables are
combined with `legacy_records`, which preserves every source BLOB and SHA-256.
The historical Btrieve declarations remain as reference, but binary
`.btr/.pre` files are not included; migration starts from an authoritative
external BUTIL export. See [migration.md](migration.md) for the exact packed
layouts and the C2/G8/G11 corrections where stale C++ field names disagreed
with actual legacy use.

## Conventions

- Field types in the original:
  - `C` — fixed-length character string (CP866 bytes in the original);
  - `N` — numeric integer (16-bit in the original);
  - `F` — 4-byte float (IEEE single precision);
  - `int` — 16-bit signed integer.
- Tag addressing — a tag is uniquely identified by:
  - `KH` — shop / line / section code (1 char);
  - `KM` — unit / apparatus / block code (1 char);
  - `KA` — analog variable code (2 chars) or `KD` — discrete variable code (2 chars).
- `PN` — panel code (2 chars): panels group tables, graphs and mimic diagrams.
- Some field codes in the original manual use Cyrillic letters that look like
  Latin (`KА`, `В`, `С`, `М`, `Р`). They are preserved byte-exact in
  `manual_b.txt`; in new code use Latin equivalents.

## File groups

| Group | Codes | Content |
|---|---|---|
| Dictionaries | VS01D03 – VS01D08 | Static named lists (shops, units, variables, panels, devices) |
| Reference tables | VS01G01 – VS01G12 | Configuration: shifts, windows, panels, tag passports, mimic diagrams |
| Runtime files | VS01C01 – VS01C06 | Current values, archive, reports, directives/log |

## Dictionaries (VS01D*)

### VS01D03 — shops, lines, etc.

| Field | Type | Length | Description |
|---|---|---|---|
| KH | C | 1 | Division code |
| NAME | C | 10 | Name |

### VS01D04 — units, apparatuses, etc.

| Field | Type | Length | Description |
|---|---|---|---|
| KH | C | 1 | Division code |
| KM | C | 1 | Apparatus code |
| NAME | C | 16 | Name |

### VS01D05 — variables

| Field | Type | Length | Description |
|---|---|---|---|
| KA | C | 2 | Variable code |
| NAME | C | 12 | Name |

### VS01D07 — panels (for tables, graphs, mimic diagrams)

| Field | Type | Length | Description |
|---|---|---|---|
| PN | C | 2 | Panel code |
| NAME | C | 15 | Name |

### VS01D08 — devices

| Field | Type | Length | Description |
|---|---|---|---|
| dv | C | 1 | Device code for window display |
| NAME | C | 18 | Device name |

## Reference tables (VS01G*)

### VS01G01 — timing characteristics

| Field | Type | Length | Description |
|---|---|---|---|
| days | int | 2 | Number of days of data retention |
| shifts | int | 2 | Number of shifts |
| s_b_m[5] | int | 2 | Shift start, minutes after midnight |
| s_t_m[5] | int | 2 | Shift end, minutes after midnight |
| h-b[5] | int | 2 | Shift start hours |
| m_b[5] | int | 2 | Shift start minutes |
| h_t[5] | int | 2 | Shift end hours |
| m_t[5] | int | 2 | Shift end minutes |

### VS01G02 — monitoring

| Field | Type | Length | Description |
|---|---|---|---|
| KOD | C | 1 | Subroutine code |
| FR | N | 2 | Call frequency per 1000-cycle loop |
| FIRST | C | 1 | First call flag for the subroutine ("Y") |

### VS01G05 — window description

| Field | Type | Length | Description |
|---|---|---|---|
| win_t | C | 1 | Window |
| dv | C | 1 | Display device code |
| B_H | int | 2 | Top boundary coordinate |
| B_L | int | 2 | Bottom boundary coordinate |
| B_L | int | 2 | Left boundary coordinate (sic: the original reuses `B_L`; likely a typo for `B_L`/`B_R` pair) |
| B_R | int | 2 | Right boundary coordinate |
| PN | C | 2 | Panel code ("activity" flag) |

### VS01G06 — panel description for current-value tables

| Field | Type | Length | Description |
|---|---|---|---|
| PN | C | 2 | Panel code |
| KH | C | 1 | Shop, line, section code |
| KM | C | 1 | Unit, apparatus, block code |
| KA_KD | C | 2 | Analog (discrete) variable code |
| LG_N | N | 2 | No. of bytes for number / analog |
| LD_N | N | 1 | No. of decimal digits / for analog |

Note: when `LG_N = 0`, the variable is discrete.

### VS01G07 — input/output subsystems (communication devices)

| Field | Type | Length | Description |
|---|---|---|---|
| PORT_N | N | 1 | Port number |
| COM_N | N | 1 | Subsystem (switch) number |
| OFFON | C | 1 | Enable flag ("yes/no") |
| N_TRY | N | 2 | Number of ADC read attempts |

### VS01G08 — analog variable data sheets

| Field | Type | Length | Description |
|---|---|---|---|
| KH | C | 1 | Shop, line, section code |
| KM | C | 1 | Unit, apparatus, block code |
| KA | C | 2 | Analog variable code |
| PORT_N | N | 1 | Port number |
| COM_N | N | 1 | Subsystem (switch) number |
| CHN_N | N | 1 | Channel number |
| SIGN | C | 1 | Processing flags by bits (see below) |
| LBC | F | 4 | Lower validity bound |
| HBC | F | 4 | Upper validity bound |
| LRB | F | 4 | Lower regulation bound |
| HRB | F | 4 | Upper regulation bound |
| LSB | F | 4 | Lower rate bound |
| HSB | F | 4 | Upper rate bound |
| LBK | F | 4 | Lower code scale bound |
| HBK | F | 4 | Upper code scale bound |
| HBE | F | 4 | Upper sensor scale bound |
| LBE | F | 4 | Lower sensor scale bound (A) |
| BKB | F | 4 | Scale coefficient B |
| BKC | F | 4 | Scale coefficient C |
| BKD | F | 4 | Scale coefficient D |
| BKE | F | 4 | Scale coefficient E |
| CR_T | C | 4 | Temperature coordinates for correction |
| CR_P | C | 4 | Pressure coordinates for correction (when B>0, density is corrected) |
| ACOR | F | 4 | Coefficient in correction formula |
| BCOR | F | 4 | Coefficient in correction formula |
| CCOR | F | 4 | Coefficient in correction formula |
| DCOR | F | 4 | Coefficient in correction formula |
| K_FTR | F | 4 | Filter coefficient |
| COUNT_MX | N | 2 | Processing multiplicity |
| C_AR_MX | N | 2 | Archiving multiplicity |
| DP_AR | N | 2 | Archive depth |

`SIGN` bits (VS01G08) are documented by the original manual as on/off,
correction, signaling, logging, rate monitoring, and archiving flags. The
native processing path uses the masks actually observed in `as_acp.cpp`:
`0x80` connected/enabled and `0x04` archive; other bits remain audit data rather
than being silently reinterpreted.

### VS01G09 — discrete variable data sheets

Empty in the original (table header only) — the structure was not filled in.

### VS01G10 — calculated variable data sheets

| Field | Type | Length | Description |
|---|---|---|---|
| KH | C | 1 | Shop, line, section code |
| KM | C | 1 | Unit, apparatus, block code |
| KA | C | 2 | Report variable code |
| KH_B | C | 1 | Shop, line, section code (base) |
| KM_B | C | 1 | Unit, apparatus, block code (base) |
| KA_B | C | 2 | Analog variable code (base) |
| COUNT_MX | N | 2 | Processing multiplicity |
| SIGN | C | 1 | Processing flags by bits (see below) |
| LRB | F | 4 | Lower regulation bound |
| HRB | F | 4 | Upper regulation bound |
| C_AR_MX | N | 2 | Archiving multiplicity |
| DP_AR | N | 2 | Archive depth |

`SIGN` masks used by the native G10 reader are `0x80` connected/enabled,
`0x40` averaging, `0x08` integration, and `0x04` archive. If both `0x40` and
`0x08` are present, averaging takes precedence, matching `Integrate()` in
`as_acp.cpp`.

### VS01G11 — mimic diagram data sheets

| Field | Type | Length | Description |
|---|---|---|---|
| PN | C | 2 | Panel code for displaying the mimic diagram (see VS01D07) |
| NSH | N | 2 | Number of Y-axis divisions |
| X1 | N | 2 | Coordinates of lower left point of bar chart or "lamp" |
| Y1 | N | 2 | (same point) |
| WD | N | 2 | Diagram width (0 for "lamps") |
| CL_B | N | 2 | Main color (0 = none) |
| CL_A | N | 2 | Alarm color |
| KH | C | 1 | Shop, line, section code |
| KM | C | 1 | Unit, apparatus, block code |
| KA [KD] | C | 2 | Analog (discrete for "lamps") variable code |

The original manual reuses the code **VS01G11** a second time for "control
variable data sheets" — that table is empty (header only), as is
**VS01G12** (regulated variable data sheets).

## Runtime files (VS01C*)

### VS01C01 — directives, messages, log

| Field | Type | Length | Description |
|---|---|---|---|
| NPP | N | 2 | Sequence number for this type |
| KTD | N | 2 | Directive number |
| STRNG | C | 40 | Directive text |
| DMP | C | 1 | Directive (D), Message (M), Log (P) |

### VS01C02 — analog variables (current values)

| Field | Type | Length | Description |
|---|---|---|---|
| KH | C | 1 | Shop, line, section code |
| KM | C | 1 | Unit, apparatus, block code |
| KA | C | 2 | Analog variable code |
| CAV | F | 4 | Current value |
| TM | F | 4 | Current time, sec |
| CNT_BYTE | C | 1 | Check byte |
| COUNT_C | N | 2 | Current processing counter |
| CN_AR_C | N | 2 | Current archiving counter |
| POS_AR | N | 2 | Current position in archive file |
| ALARM | N | 1 | "Attention" flag, display mode (see below) |

### VS01C03 — discrete variables (current values)

| Field | Type | Length | Description |
|---|---|---|---|
| KH | C | 1 | Shop, line, section code |
| KM | C | 1 | Unit, apparatus, block code |
| KD | C | 2 | Discrete variable code |
| CDV | C | 1 | Current value |
| TM | F | 4 | Current time, sec |
| ALARM | N | 1 | "Attention" flag, display mode |

### VS01C04 — report variables

| Field | Type | Length | Description |
|---|---|---|---|
| KH | C | 1 | Shop, line, section code |
| KM | C | 1 | Unit, apparatus, block code |
| KA | C | 2 | Report variable code |
| COV | F | 4 | Current value |
| TM | F | 4 | Current time, sec |
| CNT_BYTE | C | 1 | Check byte |
| COUNT_C | N | 2 | Current processing counter |
| CN_AR_C | N | 2 | Current archiving counter |
| N_MD | N | 4 | Number of averaged values |
| POS_AR | N | 2 | Current position in archive file |

### VS01C05 — archive

| Field | Type | Length | Description |
|---|---|---|---|
| KH | C | 1 | Shop, line, section code |
| KM | C | 1 | Unit, apparatus, block code |
| KA | C | 2 | Analog / report variable code |
| CV | F | 4 | Current value |
| TM | F | 4 | Current time, sec |
| CNT_BYTE | C | 1 | Check byte |
| LPN | N | 2 | Record number in archive |

### VS01C06 — report

| Field | Type | Length | Description |
|---|---|---|---|
| KH | C | 1 | Shop, line, section code |
| KM | C | 1 | Unit, apparatus, block code |
| KA | C | 2 | Analog / report variable code |
| DT | N | 2 | Date `<year><month><day>` (e.g. 911209) |
| SM | N | 2 | Shift number |
| SUP | F | 4 | Report parameter |

`ALARM` display modes (VS01C02 / VS01C03): 0 — normal; 1 — color change,
no blink; 2 — blinking, no color change; 3 — color change with blinking.

## How the files fit together

- **Dictionaries** give names to the codes used everywhere:
  KH → VS01D03, KM → VS01D04, KA/KD → VS01D05, PN → VS01D07, dv → VS01D08.
- **Passports** (VS01G08 / VS01G10) define processing of a tag:
  acquisition (PORT_N / COM_N / CHN_N → VS01G07), scaling (LBK/HBK code scale,
  LBE/HBE sensor scale, coefficients BKB–BKE), validity / regulation / rate
  bounds, correction (CR_T, CR_P, ACOR–DCOR), filtering (K_FTR) and
  processing / archiving multiplicity (COUNT_MX, C_AR_MX, DP_AR).
- **Runtime files** hold the live data: VS01C02 / VS01C03 keep current values
  and counters; VS01C05 stores archive samples (written every C_AR_MX
  processing cycles, up to DP_AR depth); VS01C06 stores shift reports keyed by
  date DT + shift SM (shift schedule comes from VS01G01).
- **Panels** (VS01G06, VS01G11 + VS01D07) define what is displayed:
  current-value tables and mimic diagrams (bar charts and "lamps").
- Legacy implementation: `legacy/db/as_btr.h` (classes Tc2–Tc6, Td03–Td07,
  Tg1–Tg11 map to these files) and `legacy/db/btr.def` (Btrieve record
  definitions).

## Native schema and coordinate notes

- `legacy_records` is the immutable audit layer; typed tables are derived views.
  Native emulator state lives separately in `tags`, `current_values`, and
  `archive_values`, so a demo sample never overwrites a historical raw record.
- Schema v3 adds `processing_profiles` (G8 coefficients, nullable active
  setpoints, legacy values/configured flags), `computed_profiles` (G10 base,
  mode, flags and counters), `processing_samples` (raw/filtered/engineering
  values and alarm bits), `shift_schedule`, `processing_settings`, and
  `shift_reports` (full date, shift, value, sample count, UTC period bounds).
- `DemoRuntime` is the only composition path for both front ends: emulator raw
  counts → `ProcessingEngine` → channels/alarms → `ComputedEngine` and
  `ShiftReportService` → repositories. Views consume DTOs and contain no SQL.
  G10/shift accumulation uses a fixed 0.5-second tick, independent of SDL FPS.
- G8 scaling preserves the linear `hbk != 0` branch and the polynomial plus
  `bke*sqrt(F)` branch, the lower `lbk` clamp, and explicit zero-span,
  negative-square-root, and non-finite errors. Active NULL limits are unset;
  legacy zero/configuration flags are not silently promoted to active alarms.
- G10 integration adds `baseValue*deltaSeconds/3600`; averaging wins over
  integration when both flags are set. Shift reports finalize on G1 schedule
  transitions, upsert by report/date/shift, and prune by retention. C6 imports
  use an explicit two-digit-year pivot and `sample_count=0` for unknown counts.
- C2 offset 17 is the signed 16-bit archive position (`init_arch`/`POS_AR`);
  offset 19 is the one-byte `alarm`/`c_pos` display mode.
- G8 bytes 2–3 are KA and the acquisition `Pass` starts at byte 4. G11 bytes
  2–5 are one tag key, not independent port/comm/chan/sign fields.
- G11 positions use 640×480 BGI screen coordinates with Y down. Vector slides
  use their logical dimensions with Y up; the native mapper applies
  `slideY = slideHeight - scaledBgiY` before constructing indicators.
- The migration report's `runtime_rows` describes seeded SQLite rows, not
  native C++ integration. Native integration is covered by `asodu-core-tests`
  and application-window runtime captures.

## Porting notes

- `int` / `N` fields are 16-bit in the original → use `std::int16_t` /
  `std::uint16_t` or SQLite `INTEGER`.
- `F` fields are 4-byte floats → `float` / SQLite `REAL`.
- `C` fields are fixed-length CP866 strings → `std::string` (UTF-8) in the
  port; convert encoding during migration.
- `ALARM` display modes map to modern UI state (normal / colored / blinking).
- Emulator `SimParams` are raw ADC counts; engineering units exist only after
  the G8 processing profile has been applied.
- Empty tables (VS01G09, VS01G12, the second VS01G11) were not used in the
  original — keep them optional in the SQLite schema.
