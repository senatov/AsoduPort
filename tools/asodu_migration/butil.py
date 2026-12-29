"""Readers for external Novell BUTIL exports and original FCR headers.

No Btrieve code is executed here. BUTIL/DOS is needed only beforehand to create
the ``-SAVE`` files consumed by this module.
"""

from __future__ import annotations

import re
from pathlib import Path

from .binary import u16


def read_save(path: Path, expected_length: int) -> list[bytes]:
    """Read decimal-length + raw-record + CRLF records ending in ``0x1a``."""
    data = path.read_bytes()
    rows: list[bytes] = []
    position = 0
    while True:
        if position >= len(data):
            raise ValueError(f"{path}: missing 0x1a terminator")
        if data[position] == 0x1A:
            if position != len(data) - 1:
                raise ValueError(f"{path}: bytes after 0x1a terminator")
            return rows
        match = re.match(rb"([0-9]+),", data[position : position + 32])
        if not match:
            raise ValueError(f"{path}: invalid record header at byte {position}")
        length = int(match.group(1))
        start = position + match.end()
        end = start + length
        if end + 2 > len(data):
            raise ValueError(f"{path}: truncated record at byte {position}")
        if data[end : end + 2] != b"\r\n":
            raise ValueError(f"{path}: missing CRLF at byte {end}")
        row = data[start:end]
        if length != expected_length:
            raise ValueError(
                f"{path}: record {len(rows)} has length {length}, expected {expected_length}"
            )
        rows.append(row)
        position = end + 2


def declared_fcr_records(path: Path) -> int | None:
    """Return the pre-v6 FCR declared record count when the header is recognized."""
    data = path.read_bytes()[:30]
    if len(data) < 30 or data[:4] not in (b"\x00\x00\x00\x00", b"FC\x00\x00"):
        return None
    return (u16(data, 0x1A) << 16) | u16(data, 0x1C)


def find_case_insensitive(directory: Path, filename: str) -> Path:
    wanted = filename.lower()
    for candidate in directory.iterdir():
        if candidate.is_file() and candidate.name.lower() == wanted:
            return candidate
    raise FileNotFoundError(f"{directory / filename}")
