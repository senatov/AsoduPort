# Legacy — original ASODU source reference (1995)

Original sources of the ASODU system: Borland C++ 3.x/4.x, MS-DOS, 1995.

- Text files were transcoded from CP866 to UTF-8.
- File names were lowercased; local `#include "..."` directives were updated.
- Files are grouped by module (`core`, `db`, `ui`, `comm`, `reports`, `docs`,
  `data`), although the original project was flat.
- Comments and documentation are translated to English (US); historical string
  literals and migrated legacy data may retain their original Russian text.

This code does **not** build as-is: it requires Borland C++ and a DOS
environment (Turbo Vision, BGI, Btrieve, DOS interrupts). It serves only as a
reference and as the basis for the incremental port in `../src`.

`data/` contains the five original AutoCAD SLD mimic slides. They are **only
input** to `tools/sld2svg`; native C++ viewers read the generated
`asodu-vector-1` JSON files in `../data/slides/`, and documentation uses the
generated SVG files. DOS executables, `btrieve.exe`, Btrieve `.btr/.pre`
databases, Borland project files, and BGI binary driver/font artifacts are
intentionally not stored in this repository.

Original runtime notes (kept for history): the program required a resident
Btrieve requester and an existing virtual disk (>290 KB) passed as the first
command-line argument, where it created its working databases. These
requirements are intentionally **not** ported. The native version uses a
software telemetry emulator and the migrated SQLite database `../data/asodu.db`;
it needs no Btrieve runtime, resident service, virtual disk, or hardware ADC.

The authoritative external BUTIL export and schema-v2 migration procedure is
documented in `../docs/migration.md`.
