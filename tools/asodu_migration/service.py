"""Transactional migration orchestration, kept separate from byte layouts."""

from __future__ import annotations

import hashlib
import json
import os
import sqlite3
import sys
import tempfile
from dataclasses import dataclass
from datetime import datetime, timezone
from pathlib import Path
from typing import Any

from .butil import declared_fcr_records, find_case_insensitive, read_save
from .demo import seed_demo
from .layouts import SPECS, Spec
from .processing import seed_processing, validate_demo_exports

ROOT = Path(__file__).resolve().parents[2]
SCHEMA = ROOT / "data" / "schema.sql"
SCHEMA_VERSION = 3


@dataclass(frozen=True)
class MigrationOptions:
    export_dir: Path
    output: Path
    report: Path | None = None
    fcr_dir: Path | None = None
    demo: bool = False


@dataclass(frozen=True)
class MigrationResult:
    report: dict[str, Any]
    output: Path
    report_path: Path | None = None
    # The DB is the canonical commit. A report failure after that commit is
    # reported as a warning, never as a failed migration with a replaced DB.
    warning: str | None = None


def insert_typed(
    connection: sqlite3.Connection,
    spec: Spec,
    source: str,
    index: int,
    raw: bytes,
) -> None:
    cursor = connection.execute(
        "INSERT INTO legacy_records "
        "(source_file, record_index, record_length, raw, sha256) VALUES (?,?,?,?,?)",
        (source, index, len(raw), raw, hashlib.sha256(raw).hexdigest()),
    )
    record_id = cursor.lastrowid
    values = spec.decode(raw)
    columns = ["record_id", *values.keys()]
    placeholders = ",".join("?" for _ in columns)
    connection.execute(
        f"INSERT INTO {spec.table} ({','.join(columns)}) VALUES ({placeholders})",
        [record_id, *values.values()],
    )


def _temporary_path(destination: Path) -> Path:
    destination.parent.mkdir(parents=True, exist_ok=True)
    descriptor, name = tempfile.mkstemp(
        prefix=f".{destination.name}.", suffix=".tmp", dir=destination.parent
    )
    os.close(descriptor)
    return Path(name)


def _remove_quietly(path: Path | None) -> None:
    if path is not None:
        path.unlink(missing_ok=True)


def _normalized_destination(path: Path) -> str:
    resolved = str(path.expanduser().resolve(strict=False))
    # POSIX normcase does not model macOS's default case-insensitive volumes.
    return resolved.casefold() if sys.platform == "darwin" else resolved


def _paths_alias(left: Path, right: Path) -> bool:
    if _normalized_destination(left) == _normalized_destination(right):
        return True
    try:
        return os.path.samefile(left, right)
    except (FileNotFoundError, NotADirectoryError):
        return False
    except OSError as error:
        raise ValueError(
            f"cannot verify whether {left} and {right} are the same file: {error}"
        ) from error


def _ensure_replaceable_destination(output: Path) -> None:
    for suffix in ("-wal", "-shm", "-journal"):
        sidecar = Path(f"{output}{suffix}")
        if sidecar.exists() or sidecar.is_symlink():
            raise ValueError(
                f"destination sidecar exists: {sidecar}; close all SQLite "
                "connections and checkpoint/remove it before migration"
            )


def _validate_output_paths(options: MigrationOptions) -> None:
    _ensure_replaceable_destination(options.output)
    if options.report is None:
        return
    protected = [
        options.output,
        *(Path(f"{options.output}{suffix}") for suffix in ("-wal", "-shm", "-journal")),
    ]
    for candidate in protected:
        if _paths_alias(options.report, candidate):
            raise ValueError("report and database output/sidecars must be different files")


def _validate_input_aliases(
    options: MigrationOptions, source_paths: dict[str, Path]
) -> None:
    protected = [SCHEMA, *source_paths.values()]
    if options.fcr_dir:
        protected.extend(
            find_case_insensitive(options.fcr_dir, name + ".BTR") for name in SPECS
        )
    destinations = [options.output]
    if options.report is not None:
        destinations.append(options.report)
    for destination in destinations:
        for source in protected:
            if _paths_alias(destination, source):
                raise ValueError(
                    f"output/report may not overwrite migration input: {source}"
                )


def _write_report_temporary(report: dict[str, Any], destination: Path) -> Path:
    """Fully write the report before the canonical DB replacement."""
    temporary = _temporary_path(destination)
    try:
        with temporary.open("w", encoding="utf-8") as stream:
            json.dump(report, stream, ensure_ascii=False, indent=2)
            stream.write("\n")
            stream.flush()
            os.fsync(stream.fileno())
        return temporary
    except Exception:
        _remove_quietly(temporary)
        raise


def _runtime_rows(connection: sqlite3.Connection) -> dict[str, int]:
    return {
        table: connection.execute(f"SELECT COUNT(*) FROM {table}").fetchone()[0]
        for table in (
            "tags",
            "current_values",
            "archive_values",
            "processing_profiles",
            "computed_profiles",
            "processing_samples",
            "shift_schedule",
            "shift_reports",
        )
    }


def _load_exports(options: MigrationOptions) -> tuple[dict[str, list[bytes]], dict[str, Path]]:
    if not options.export_dir.is_dir():
        raise ValueError(f"export directory does not exist: {options.export_dir}")
    exports: dict[str, list[bytes]] = {}
    source_paths: dict[str, Path] = {}
    for name, spec in SPECS.items():
        path = find_case_insensitive(options.export_dir, name + ".SAV")
        source_paths[name] = path
        exports[name] = read_save(path, spec.length)
    return exports, source_paths


def migrate(options: MigrationOptions) -> MigrationResult:
    """Build a new DB off to the side, then atomically install that DB.

    The optional JSON report is also completely written before DB installation.
    Once the DB has been installed, a report rename failure is a warning in the
    returned result; it cannot retroactively turn a successful DB migration
    into a misleading exit status 1.
    """
    if not SCHEMA.is_file():
        raise ValueError(f"schema not found: {SCHEMA}")
    _validate_output_paths(options)

    exports, source_paths = _load_exports(options)
    _validate_input_aliases(options, source_paths)
    if options.demo:
        validate_demo_exports(exports)
    temporary_db = _temporary_path(options.output)
    temporary_report: Path | None = None
    connection: sqlite3.Connection | None = None
    database_committed = False
    report: dict[str, Any] = {
        "schema_version": SCHEMA_VERSION,
        "generated_at": datetime.now(timezone.utc).isoformat(),
        "export_format": "Novell BUTIL 5.12 -SAVE (decimal length + raw record + CRLF + 0x1a)",
        "demo_enabled": options.demo,
        "total_records": 0,
        "tables": [],
        "runtime_rows": {},
        "notes": [
            "All source records are preserved in legacy_records with SHA-256 hashes.",
            "CP866 text fields are decoded to UTF-8; raw bytes remain authoritative.",
            "Demo tag mappings are explicit and editable in tags.legacy_key.",
            "G8 bytes 2..3 are KA; acquisition Pass starts at byte 4.",
            "G11 bytes 2..5 are one tag key, not independent I/O fields.",
            "C2 offset 17 is the 16-bit archive position; offset 19 is ALARM/display mode.",
            "runtime_rows describes seeded SQLite rows, not native C++ runtime verification.",
            "Schema v3 adds editable G8/G10 processing profiles, samples and shift reports.",
            "Active demo setpoints are nullable and separate from legacy zero/audit fields.",
            "C6 years use a documented pivot; imported reports have sample_count=0 (unknown).",
        ],
    }

    try:
        connection = sqlite3.connect(temporary_db)
        connection.execute("PRAGMA foreign_keys = ON")
        connection.executescript(SCHEMA.read_text(encoding="utf-8"))
        with connection:
            for name, spec in SPECS.items():
                source = name + ".BTR"
                rows = exports[name]
                for index, raw in enumerate(rows):
                    insert_typed(connection, spec, source, index, raw)
                declared = None
                if options.fcr_dir:
                    fcr_path = find_case_insensitive(options.fcr_dir, source)
                    declared = declared_fcr_records(fcr_path)
                matches = None if declared is None else int(declared == len(rows))
                source_sha256 = hashlib.sha256(source_paths[name].read_bytes()).hexdigest()
                connection.execute(
                    "INSERT INTO migration_tables "
                    "(table_name,source_file,record_length,declared_records,migrated_records,source_sha256,count_matches) "
                    "VALUES (?,?,?,?,?,?,?)",
                    (
                        spec.table,
                        source,
                        spec.length,
                        declared,
                        len(rows),
                        source_sha256,
                        matches,
                    ),
                )
                report["tables"].append(
                    {
                        "source": source,
                        "export": source_paths[name].name,
                        "table": spec.table,
                        "record_length": spec.length,
                        "declared_records": declared,
                        "migrated_records": len(rows),
                        "count_matches": matches,
                        "sha256": source_sha256,
                    }
                )
                report["total_records"] += len(rows)
                if matches == 0:
                    raise ValueError(
                        f"{source}: FCR declares {declared} records, export contains {len(rows)}"
                    )
            if options.demo:
                seed_demo(connection, exports)
                seed_processing(connection, exports)
            for key_name, value in (
                ("schema_version", str(SCHEMA_VERSION)),
                ("migration_source", "BUTIL 5.12 -SAVE"),
                ("migrated_at", report["generated_at"]),
                ("demo_enabled", "1" if options.demo else "0"),
            ):
                connection.execute(
                    "INSERT OR REPLACE INTO app_meta(key,value) VALUES (?,?)",
                    (key_name, value),
                )
        report["runtime_rows"] = _runtime_rows(connection)
        connection.close()
        connection = None

        if options.report:
            temporary_report = _write_report_temporary(report, options.report)

        _validate_output_paths(options)
        os.replace(temporary_db, options.output)
        database_committed = True

        warning = None
        if temporary_report and options.report:
            try:
                os.replace(temporary_report, options.report)
            except OSError as error:
                warning = (
                    f"database committed at {options.output}, but report "
                    f"{options.report} could not be installed: {error}"
                )
            finally:
                _remove_quietly(temporary_report)
                temporary_report = None
        return MigrationResult(report, options.output, options.report, warning)
    except Exception:
        if connection is not None:
            connection.close()
        if not database_committed:
            _remove_quietly(temporary_db)
        _remove_quietly(temporary_report)
        raise
