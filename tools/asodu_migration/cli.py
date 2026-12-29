"""Command-line interface for the ASODU Btrieve-to-SQLite migration."""

from __future__ import annotations

import argparse
import sqlite3
import sys
from pathlib import Path

from .service import MigrationOptions, migrate


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Migrate authoritative BUTIL -SAVE exports into ASODU SQLite."
    )
    parser.add_argument("--export-dir", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--report", type=Path)
    parser.add_argument(
        "--fcr-dir",
        type=Path,
        help="optional original .BTR directory for count validation",
    )
    parser.add_argument(
        "--demo",
        action="store_true",
        help="seed native demo tags and matching legacy history",
    )
    return parser


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    options = MigrationOptions(
        export_dir=args.export_dir,
        output=args.output,
        report=args.report,
        fcr_dir=args.fcr_dir,
        demo=args.demo,
    )
    try:
        result = migrate(options)
    except (OSError, ValueError, sqlite3.Error) as error:
        print(f"migration failed: {error}", file=sys.stderr)
        return 1

    report = result.report
    print(f"Migrated {report['total_records']} records into {result.output}")
    for table in report["tables"]:
        print(
            f"  {table['source']:8} -> {table['table']:32} "
            f"{table['migrated_records']:5} records (FCR match: {table['count_matches']})"
        )
    print(
        "Native demo rows: "
        + ", ".join(f"{name}={count}" for name, count in report["runtime_rows"].items())
    )
    if result.warning:
        print(f"warning: {result.warning}", file=sys.stderr)
    return 0
