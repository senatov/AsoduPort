#!/usr/bin/env python3
"""CLI entry point for the modular ASODU BUTIL-to-SQLite migration."""

from __future__ import annotations

if __package__:
    from .asodu_migration.cli import main
else:
    from asodu_migration.cli import main


if __name__ == "__main__":
    raise SystemExit(main())
