# AsoduPort

Нативный порт системы **АСОДУ** (автоматизированная система оперативно-диспетчерского
управления, 1995) с MS-DOS / Borland C++ на современный **C++20** и macOS (Apple Silicon).

- Интерфейс: [tvision](https://github.com/magiblot/tvision) — современный
  кроссплатформенный порт Turbo Vision 2.0 с поддержкой UTF-8 (лицензия MIT)
- Компилятор: Apple Clang (Xcode), стандарт C++20
- Сборка: CMake; Xcode-проект генерируется из `CMakeLists.txt`
- База данных: **SQLite** вместо Btrieve (см. раздел «Замена Btrieve»)

## Структура репозитория

- `src/` — новый код порта (C++20): каркас TUI-приложения
- `legacy/` — оригинальные исходники 1995 года: перекодированы из CP866 в UTF-8,
  имена файлов приведены к нижнему регистру, файлы разложены по модулям:
  - `legacy/core/` — ядро системы: `beta.cpp/.h`, `as_init.cpp`, `as_curr.cpp`, `as_tune.cpp`
  - `legacy/db/` — слой доступа к Btrieve: `as_btr.cpp/.h`, `mscbfdsk.c/.h`, `btr.def`,
    `checker.cpp/.h`, `copy_to.cpp/.h`
  - `legacy/ui/` — интерфейс Turbo Vision и графика BGI: `asrepdlg.cpp`, `gadgets.*`,
    `tcolortx.*`, `tinplong.*`, `asod_bgi.cpp`, `asod_gra.cpp`, `as_graf.cpp`
  - `legacy/comm/` — обмен с устройствами через COM-порты: `as_acp.cpp/.h`, `asod_acp.asm`
  - `legacy/reports/` — генератор отчётов: `asgenrep.cpp`
  - `legacy/docs/` — `manual_b.txt` (структура баз данных), `raport.txt`
  - `legacy/build/` — оригинальные файлы проекта Borland: `beta.prj`, `beta.dsk`, `d.bat`, `p.bat`
  - `legacy/bin/` — `beta.exe`, `btrieve.exe`, `swapecho.com`, `egavga.obj`, `rlit.chr`
  - `legacy/data/` — базы Btrieve (`.btr`, `.pre`) и мнемосхемы AutoCAD (`.sld`)
- `CMakeLists.txt` — единый конфиг сборки; tvision подтягивается через FetchContent
  (закреплён на коммите `a098e9a`)

Legacy-код выложен как справочный материал и основа для портирования; в текущем виде
он не собирается (требует Borland C++ и DOS) — подробнее в `legacy/README.md`.

## Сборка и запуск

Через Xcode:

```bash
cmake -G Xcode -B build-xcode
open build-xcode/AsoduPort.xcodeproj
```

Из командной строки:

```bash
cmake -B build
cmake --build build --parallel
./build/asodu          # TUI-приложение, запускать в терминале
```

Управление: `Alt+S` — меню «Система», `Alt+X` — выход, `F10` — меню.

## Замена Btrieve

Btrieve — это **не объектная**, а запись-ориентированная (навигационная) СУБД
с индексами, ISAM-подобная (Novell/Pervasive, 1982). В DOS доступ к ней выполнялся
через резидентный requester `BTRIEVE.EXE` (прерывание INT 2Fh, функция AB00h —
см. `legacy/db/mscbfdsk.c`), поэтому оригинал не отвязать от DOS-окружения.

В порте слой БД заменяется на **SQLite** — встраиваемую СУБД без резидентных
компонентов и внешних процессов. Описание структур данных взято из
`legacy/docs/manual_b.txt`:

- словари VS01D* (цеха, агрегаты, переменные, панели, устройства);
- справочники VS01G* (смены, окна, панели, паспорта аналоговых/дискретных/
  расчётных переменных с уставками и коэффициентами, мнемосхемы);
- рабочие файлы VS01C* (текущие значения, архив, отчёты, протокол).

Миграция существующих `.btr` — отдельный этап: экспорт через DOSBox Staging +
`btrieve.exe` либо парсер формата Btrieve.

## Этапы портирования

1. [x] Каркас TUI на tvision, генерация Xcode-проекта из CMake
2. [ ] Модели данных C++20 по `manual_b.txt`
3. [ ] Слой БД на SQLite + миграция данных `.btr`
4. [ ] Бизнес-логика: масштабирование сигналов, уставки, архивирование,
       сменные отчёты (`as_curr.cpp`, `as_tune.cpp`, `asgenrep.cpp`)
5. [ ] Мнемосхемы: конвертер AutoCAD SLD → SVG, «фонарики» и диаграммы
       (`asod_bgi.cpp`, `asod_gra.cpp`, `as_graf.cpp`)
6. [ ] Эмулятор телеметрии вместо DOS COM-портов (`as_acp.cpp`, `asod_acp.asm`)

## Справочно: запуск оригинала в эмуляторе

Установлен DOSBox Staging (`brew install --cask dosbox-staging-app`).
Запуск **проверен: оригинал работает**, включая резидентный Btrieve.
Условия, выясненные опытным путём:

- русская кодовая страница: `--set country=7 --set "keyboard_layout=ru 866"`
  (настройки `codepage`/`keyboardlayout` в версии 0.83 не существует,
  кодовая страница задаётся через `keyboard_layout`);
- первый параметр `beta.exe` — имя **существующего** диска под рабочие файлы
  («виртуальный диск», >290 КБ; программа создаёт на нём базы C2…C6, D03…);
- перед запуском загружается резидент `btrieve.exe`.

```bash
mkdir -p /tmp/asodu_vdisk    # «виртуальный диск» под рабочие базы
"/Applications/DOSBox Staging.app/Contents/MacOS/dosbox" \
  --set country=7 --set "keyboard_layout=ru 866" \
  -c "mount c /Users/senat/Downloads/Asodu" \
  -c "mount d /tmp/asodu_vdisk" \
  -c "c:" -c "btrieve.exe" -c "beta.exe D:"
```

Управление: F10 — меню, Esc — закрыть панель, Alt-X — выход,
Ctrl+F10 — освободить захваченную мышь.
Версия оригинала: ASODU SYSTEM V 1.9, CSNT Moscow 1992–1995.
