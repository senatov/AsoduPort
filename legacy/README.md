# Legacy — original ASODU code (1995)

Original sources of the ASODU system: Borland C++ 3.x/4.x, MS-DOS, 1995.

- Text files transcoded from CP866 to UTF-8.
- File names lowercased; local `#include "..."` directives updated accordingly.
- Files grouped by module (`core`, `db`, `ui`, `comm`, `reports`, `docs`,
  `build`, `bin`, `data`), although the original project was flat: the Borland
  IDE project `build/beta.prj` expected all files in one directory.
- Comments and documentation are translated to English (US); string literals
  are kept exactly as in the original program.

This code does **not** build as-is: it requires Borland C++ and a DOS
environment (Turbo Vision, BGI, Btrieve, DOS interrupts). It serves as a
reference and as the basis for the incremental port in `../src`.

Binary files (`bin/`, `data/`) are unchanged: executables, the EGAVGA driver
and BGI font, Btrieve databases, AutoCAD SLD mimic slides.

Original runtime notes (kept for history): the program required a resident
Btrieve requester (`btrieve.exe`) and an existing "virtual disk" (>290 KB)
passed as the first command-line argument, where it created its working
 databases (C2...C6, D03...). These requirements are intentionally **not**
ported to the native version: the native port uses a software telemetry
emulator and SQLite instead.
