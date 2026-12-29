# AsoduPort

Native port of the **ASODU** system (automated dispatch control system, 1995)
from MS-DOS / Borland C++ to modern **C++20** on macOS (Apple Silicon).

- UI: [tvision](https://github.com/magiblot/tvision) — a modern cross-platform
  port of Turbo Vision 2.0 with UTF-8 support (MIT license)
- Compiler: Apple Clang (Xcode), C++20
- Build: CMake; the Xcode project is generated from `CMakeLists.txt`
- Data source: **software telemetry emulator** — no hardware ADC, no serial
  ports required
- Database: **SQLite** instead of Btrieve (see "Btrieve replacement")
- Language: **English (US)** across UI, code comments and documentation

## Repository layout

- `src/` — new port code (C++20):
  - `main.cpp` — TUI application (TApplication, menu, live "Current values" panel)
  - `emulator.h/.cpp` — telemetry emulator: analog tags (sine + noise with
    setpoints and alarms) and discrete tags (pumps, emergency stop)
- `legacy/` — original 1995 sources, transcoded from CP866 to UTF-8, file names
  lowercased, comments and docs translated to English, grouped by module:
  - `legacy/core/` — system core: `beta.cpp/.h`, `as_init.cpp`, `as_curr.cpp`, `as_tune.cpp`
  - `legacy/db/` — Btrieve access layer: `as_btr.cpp/.h`, `mscbfdsk.c/.h`, `btr.def`,
    `checker.cpp/.h`, `copy_to.cpp/.h`
  - `legacy/ui/` — Turbo Vision UI and BGI graphics: `asrepdlg.cpp`, `gadgets.*`,
    `tcolortx.*`, `tinplong.*`, `asod_bgi.cpp`, `asod_gra.cpp`, `as_graf.cpp`
  - `legacy/comm/` — COM-port device exchange: `as_acp.cpp/.h`, `asod_acp.asm`
  - `legacy/reports/` — report generator: `asgenrep.cpp`
  - `legacy/docs/` — `manual_b.txt` (database structure), `raport.txt`
  - `legacy/build/` — original Borland project files: `beta.prj`, `beta.dsk`, `d.bat`, `p.bat`
  - `legacy/bin/` — `beta.exe`, `btrieve.exe`, `swapecho.com`, `egavga.obj`, `rlit.chr`
  - `legacy/data/` — Btrieve databases (`.btr`, `.pre`) and AutoCAD mimic slides (`.sld`)
- `CMakeLists.txt` — single build config; tvision is fetched via FetchContent
  (pinned to commit `a098e9a`)

The legacy code is reference material and the basis for the port; it does not
build as-is (requires Borland C++ and DOS) — see `legacy/README.md`.
String literals in legacy sources are kept exactly as in the original program.

## Build and run

Via Xcode:

```bash
cmake -G Xcode -B build-xcode
open build-xcode/AsoduPort.xcodeproj
```

From the command line:

```bash
cmake -B build
cmake --build build --parallel
./build/asodu          # TUI application, run in a terminal
```

Controls: `Alt+S` — System menu, `Alt+X` — exit, `F10` — menu.
The "Current values (emulated)" panel refreshes twice per second; tags that
leave their setpoints show `ALARM`.

## Btrieve replacement

Btrieve is **not** an object database; it is a record-oriented (navigational)
DBMS with indexes, ISAM-like (Novell/Pervasive, 1982). On DOS it was accessed
through a resident requester (`BTRIEVE.EXE`, interrupt INT 2Fh, function AB00h
— see `legacy/db/mscbfdsk.c`).

The port replaces the database layer with **SQLite** — an embedded DBMS with
no resident components or external processes. Data structures are described in
`legacy/docs/manual_b.txt`:

- VS01D* dictionaries (shops, units, variables, panels, devices);
- VS01G* reference tables (shifts, windows, panels, analog/discrete/computed
  tag passports with setpoints and coefficients, mimic diagrams);
- VS01C* runtime files (current values, archive, reports, log).

Migrating the existing `.btr` files is a separate stage (export or a Btrieve
format parser).

## Porting stages

1. [x] TUI skeleton on tvision, Xcode project generated from CMake
2. [x] Telemetry emulator + live "Current values" panel (no hardware ADC,
       no virtual disk)
3. [ ] C++20 data models from `manual_b.txt`
4. [ ] SQLite layer + `.btr` data migration
5. [ ] Business logic: signal scaling, setpoints/alarms, archiving,
       shift reports (`as_curr.cpp`, `as_tune.cpp`, `asgenrep.cpp`)
6. [ ] Mimic diagrams: AutoCAD SLD → SVG converter (`asod_bgi.cpp`,
       `asod_gra.cpp`, `as_graf.cpp`)

## Deliberately not ported

- The original's "virtual disk" requirement (an existing drive with >290 KB
  passed as the first argument for runtime Btrieve files) — irrelevant for
  the native version.
- Hardware ADC / COM-port data acquisition — replaced by the telemetry
  emulator.
