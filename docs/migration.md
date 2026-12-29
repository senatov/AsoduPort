# Btrieve → SQLite migration contract

## Scope

The native build and native applications never execute Btrieve, BUTIL, DOSBox,
a resident requester, or a DOS interrupt handler. Those tools are needed only
once, outside the native runtime, to make an authoritative export of an old
installation.

The original `.BTR` files are not returned to this repository. Work on copies;
the raw records in SQLite are the audit trail, not a replacement for keeping a
separate backup of the original installation.

## 1. Authoritative external export

The export used for this repository was produced with Goldstar Software BUTIL
5.12 (`BUTIL5.ZIP`) and the original resident `BTRIEVE.EXE` under DOSBox
Staging. The utility was run against copies of the original tables.

The DOS command form for each table was:

```text
butil.exe -save d:\TABLE.btr e:\TABLE.sav > c:\TABLE.log
```

The resulting `.SAV` stream is parsed as:

```text
decimal-record-length "," raw-record CRLF ... 0x1A
```

The comma is ASCII and the quotation marks are not part of the format. The
importer rejects truncated records, wrong record lengths, missing
CRLF, a missing terminator, and bytes after the terminator.

Raw Btrieve page scanning was rejected as an authority: inactive pages and
stale records produced counts that disagreed with the FCR declarations. The
BUTIL export counts below match the original FCR declarations.

## 2. Import command

From the repository root, with the external export directory and optional
original FCR directory adjusted for the local machine:

```bash
python3 tools/migrate_btrieve.py \
  --export-dir /tmp/btrieve-saved \
  --fcr-dir /Users/senat/Downloads/Asodu \
  --output data/asodu.db \
  --report data/migration-report.json \
  --demo
```

`--demo` is optional. It seeds the explicitly documented demo tags and matching
legacy analog history. Without it, the migrated legacy tables are still built,
but native `tags`, `current_values`, and `archive_values` remain empty. The
report records this choice in `demo_enabled` and records the resulting native
row counts in `runtime_rows`.

The CLI is a thin wrapper. Implementation responsibilities are in:

- `tools/asodu_migration/binary.py` — primitive packed-value decoders;
- `tools/asodu_migration/layouts.py` — legacy byte layouts and `Spec` validation;
- `tools/asodu_migration/butil.py` — external `.SAV`/FCR readers;
- `tools/asodu_migration/demo.py` — explicit demo mappings and seed data;
- `tools/asodu_migration/service.py` — transaction and file-commit orchestration;
- `tools/asodu_migration/cli.py` — argument parsing and output.

## 3. Migrated tables

| Source | Typed table | Bytes/record | Records |
|---|---|---:|---:|
| C2 | `runtime_analog_current` | 24 | 62 |
| C3 | `runtime_discrete_current` | 9 | 1 |
| C4 | `runtime_report_current` | 23 | 5 |
| C5 | `runtime_archive` | 15 | 4765 |
| C6 | `runtime_shift_reports` | 12 | 52 |
| D03 | `dictionary_shops` | 11 | 9 |
| D04 | `dictionary_units` | 17 | 40 |
| D05 | `dictionary_variables` | 22 | 43 |
| D06 | `dictionary_discrete_variables` | 22 | 3 |
| D07 | `dictionary_panels` | 17 | 9 |
| G1 | `config_timing` | 104 | 1 |
| G4 | `config_slide_catalog` | 31 | 5 |
| G6 | `config_panel_items` | 8 | 39 |
| G7 | `config_multiplexers` | 5 | 4 |
| G8 | `config_analog_passports` | 98 | 31 |
| G10 | `config_computed_passports` | 23 | 5 |
| G11 | `config_mimic_elements` | 22 | 27 |
| **Total** | | | **5101** |

The byte lengths above are measured from the authoritative exports, not from
host C++ `sizeof`. Several old declarations overstate their buffers: D03/D04/
D05/D07 use 11/17/22/17-byte records respectively, and C3 has no room for the
manual's additional ALARM byte. The importer follows the actual record length
and preserves the complete raw record rather than inventing missing fields.

Every source record is inserted into `legacy_records` with its source filename,
zero-based record index, byte length, raw BLOB, and SHA-256. Typed tables refer
to that audit record by `record_id`.

## 4. Schema-v2 layout corrections

The first typed migration matched counts but had semantic decoding errors.
Schema version 2 corrects the layout and the C++ reader together.

### C2 — current analog values

- Bytes `0..3`: four-byte tag key.
- Offset `17`: signed 16-bit archive position. Legacy acquisition calls this
  field `init_arch`; VS01C02 calls the corresponding field `POS_AR`.
- Offset `19`: one-byte `alarm`/display mode. The old C++ name is `c_pos`.
- Offset `20`: diagram float.

The former one-byte `archive_position` at offset 19 and separate
`init_archive` column were wrong. The raw record remains available for audit.

### G8 — analog passports

- Bytes `0..3`: complete tag key; bytes `2..3` are also exposed as
  `variable_key` (KA).
- The acquisition `Pass` structure starts at byte **4**, as shown by
  `memcpy(..., g8->dat.buf+4, sizeof(Pass_Rec))` in the legacy code.
- Bytes `4..7`: `port`, `comm`, `chan`, `sign`.
- Floats begin at byte 8; the three 16-bit counters are at 92, 94, and 96.

The stale `on_off`/`tries` names in the old header are not independent G8
fields and are intentionally absent from the typed schema.

### G11 — mimic elements

- Bytes `0..1`: slide code.
- Bytes `2..5`: one four-byte C2 tag key (`Kod`).
- Byte `6`: element type; coordinates and color follow in the packed layout.

The old `port`/`comm`/`chan`/`sign` column names were aliases of the same key
bytes, not independent acquisition data. They are intentionally absent from
`config_mimic_elements` and from the C++ `MimicElement` model.

### G4 — slide catalog

The old field named `color` at offset 28 is copied to `Sld_Code` by
`as_init.cpp`; it is therefore represented as `slide_code`. The available
background byte is at offset 30. The logical record is 31 bytes although the
old `int back_gr` declaration overruns it by one byte; no missing byte is
invented.

## 5. Demo mappings are not historical claims

The demo seed uses these editable mappings:

| Demo tag | Legacy key |
|---|---|
| T-101 | `01040001` |
| P-101 | `01040002` |
| F-101 | `01040004` |
| L-101 | `01040006` |
| V-101 | `01040007` |
| M-101, M-102, AL-01 | `NULL` / demo-only |

The names are modern demonstration labels. `tags.map_source` distinguishes
`legacy-key-demo` from `demo-only`. Unmapped G11 keys remain in SQLite and are
reported as unmapped by the native mapper.

## 6. Verification

Run the modular tests:

```bash
PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover \
  -s tests -p 'test_*.py' -v
./build-xcode/Debug/asodu-core-tests
```

Useful independent SQLite checks:

```bash
sqlite3 data/asodu.db \
  'PRAGMA integrity_check; PRAGMA foreign_key_check; SELECT COUNT(*) FROM legacy_records;'
```

Expected results are `ok`, no foreign-key rows, and `5101`. The tests additionally
compare typed C2/G8/G11 values directly with independent raw-byte calculations,
so a matching record count cannot hide a wrong offset or width.

For runtime tests, copy the DB first; never use the canonical file as a write
fixture:

```bash
cp data/asodu.db /tmp/asodu-test.db
ASODU_DB=/tmp/asodu-test.db ./build-xcode/Debug/asodu-mimic \
  --slide 1 --seconds 2 --shot /tmp/asodu-test.bmp
```

## 7. File-commit and report failure policy

The importer builds a new SQLite file beside the destination and installs it
with `os.replace()` only after a successful transaction. The optional report is
fully written to a temporary file before that installation.

- An export, schema, transaction, or pre-commit report error removes temporary
  files and leaves the old DB untouched.
- Once the new DB is installed, it is the canonical commit. A report-rename
  error is returned as `MigrationResult.warning` and printed as a warning; the
  CLI does not incorrectly return status 1 after the old DB has been replaced.

`runtime_rows` in the report is a statement about seeded SQLite rows only.
Native integration is established separately by `asodu-core-tests` and the SDL
runtime capture.
