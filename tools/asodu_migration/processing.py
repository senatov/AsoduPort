"""Seed native processing configuration from authoritative legacy exports.

The immutable typed tables remain the audit source.  This module creates the
editable native vertical slice: G8 scaling, explicit demo setpoints, G10
computed reports, G1 shift slots, and historical C6 report IDs.
"""

from __future__ import annotations

import json
import sqlite3
from datetime import datetime, timedelta, timezone
from typing import Any

from .demo import DEMO_TAGS
from .layouts import SPECS


REPORT_CODES = {
    "01040021": "R-101",
    "01040022": "R-102",
    "01040023": "R-103",
    "01040024": "R-104",
    "01040025": "R-105",
}

# These are deliberately demo-active limits, not claims that the old zeros
# were configured setpoints.  They are editable in processing_profiles.
ACTIVE_VALIDITY_LIMITS = {
    "T-101": (0.0, 1202.0),
    "P-101": (0.0, 100.0),
    "F-101": (0.0, 300.0),
    "L-101": (0.0, 150.0),
    "V-101": (0.0, 10.0),
    "X-101": (0.0, 100.0),
}

DEMO_CLOCK_BASE = datetime(1995, 3, 1, 15, 8, tzinfo=timezone.utc)
DEMO_CLOCK_SCALE = 60.0


def _decoded(exports: dict[str, list[bytes]], name: str) -> list[dict[str, Any]]:
    spec = SPECS[name]
    return [spec.decode(raw) for raw in exports.get(name, [])]


def _required(row: dict[str, Any], field: str) -> float:
    value = row.get(field)
    if value is None:
        raise ValueError(f"legacy {field} is not finite")
    return float(value)


def _configured(value: Any) -> int:
    # The old format has no separate validity bit.  Preserve the raw value and
    # expose an explicit flag so a future editor can represent configured zero.
    return int(value is not None and float(value) != 0.0)


def _insert(connection: sqlite3.Connection, table: str, values: dict[str, Any]) -> None:
    columns = ",".join(values)
    placeholders = ",".join(f":{column}" for column in values)
    connection.execute(
        f"INSERT INTO {table} ({columns}) VALUES ({placeholders})", values
    )


def _full_year(two_digit_year: int) -> int:
    # C6 stores one byte.  Use a documented pivot rather than letting C++
    # tm_year or a host-dependent interpretation choose the century.
    return 1900 + two_digit_year if two_digit_year >= 70 else 2000 + two_digit_year


def _epoch(year: int, month: int, day: int, minute: int) -> int:
    return int(
        (datetime(year, month, day, tzinfo=timezone.utc) + timedelta(minutes=minute)).timestamp()
    )


def _seed_profiles(
    connection: sqlite3.Connection, exports: dict[str, list[bytes]]
) -> None:
    passports = {row["tag_key"]: row for row in _decoded(exports, "G8")}
    for tag in DEMO_TAGS:
        if tag.discrete or not tag.legacy_key or tag.legacy_key not in passports:
            continue
        row = passports[tag.legacy_key]
        validity_low, validity_high = ACTIVE_VALIDITY_LIMITS[tag.code]
        values = {
            "tag_code": tag.code,
            "legacy_key": tag.legacy_key,
            "enabled": int(bool(row["sign"] & 0x80)),
            "lbk": _required(row, "lbk"),
            "hbk": _required(row, "hbk"),
            "lbe": _required(row, "lbe"),
            "hbe": _required(row, "hbe"),
            "bkb": _required(row, "bkb"),
            "bkc": _required(row, "bkc"),
            "bkd": _required(row, "bkd"),
            "bke": _required(row, "bke"),
            "k_ftr": _required(row, "k_ftr"),
            "validity_low": validity_low,
            "validity_high": validity_high,
            "regulation_low": tag.low_limit,
            "regulation_high": tag.high_limit,
            "rate_low": None,
            "rate_high": None,
            "legacy_lbc": row["lbc"],
            "legacy_hbc": row["hbc"],
            "legacy_lrb": row["lrb"],
            "legacy_hrb": row["hrb"],
            "legacy_lsb": row["lsb"],
            "legacy_hsb": row["hsb"],
            "legacy_lbc_configured": _configured(row["lbc"]),
            "legacy_hbc_configured": _configured(row["hbc"]),
            "legacy_lrb_configured": _configured(row["lrb"]),
            "legacy_hrb_configured": _configured(row["hrb"]),
            "legacy_lsb_configured": _configured(row["lsb"]),
            "legacy_hsb_configured": _configured(row["hsb"]),
            "setpoint_source": "demo-active+legacy-audit",
        }
        _insert(connection, "processing_profiles", values)


def _seed_computed(
    connection: sqlite3.Connection, exports: dict[str, list[bytes]]
) -> None:
    tags_by_key = {tag.legacy_key: tag for tag in DEMO_TAGS if tag.legacy_key}
    for row in _decoded(exports, "G10"):
        report_code = REPORT_CODES.get(row["tag_key"])
        if report_code is None:
            # Unknown legacy reports stay available in config_computed_passports
            # and legacy_records; they are not silently assigned a demo name.
            continue
        base_key = (
            f"{row['base_shop_code']:02X}{row['base_unit_code']:02X}"
            f"{row['analog_key']}"
        )
        base_tag = tags_by_key.get(base_key)
        if base_tag is None:
            raise ValueError(f"{row['tag_key']}: no demo base tag for {base_key}")
        flags = int(row["flags"])
        if not flags & 0x48:
            raise ValueError(f"{row['tag_key']}: neither average nor integral is set")
        low = row["lrb"]
        high = row["hrb"]
        values = {
            "report_code": report_code,
            "legacy_key": row["tag_key"],
            "base_tag_code": base_tag.code,
            "mode": "average" if flags & 0x40 else "integral",
            "legacy_flags": flags,
            "enabled": int(bool(flags & 0x80)),
            "archive_enabled": int(bool(flags & 0x04)),
            "count_max": int(row["count_obr"]),
            "archive_max": int(row["count_arc"]),
            "archive_depth": int(row["depth_arc"]),
            "regulation_low": low if low is not None or high is not None else None,
            "regulation_high": high if low is not None or high is not None else None,
        }
        _insert(connection, "computed_profiles", values)


def _seed_schedule(
    connection: sqlite3.Connection, exports: dict[str, list[bytes]]
) -> list[dict[str, Any]]:
    timing = _decoded(exports, "G1")
    if not timing:
        return []
    row = timing[0]
    starts = json.loads(row["s_b_m_json"])
    ends = json.loads(row["s_t_m_json"])
    shifts = int(row["shifts"])
    if len(starts) != shifts or len(ends) != shifts:
        raise ValueError("G1 shift count does not match its schedule arrays")
    slots = []
    for index, (start, end) in enumerate(zip(starts, ends), start=1):
        slot = {"slot": index, "start_minute": int(start), "end_minute": int(end)}
        _insert(connection, "shift_schedule", slot)
        slots.append(slot)
    settings = {
        "shift_retention_days": str(int(row["days"])),
        "demo_clock_base_epoch": str(int(DEMO_CLOCK_BASE.timestamp())),
        "demo_clock_scale": str(DEMO_CLOCK_SCALE),
        "schedule_source": "G1",
    }
    for key, value in settings.items():
        connection.execute(
            "INSERT OR REPLACE INTO processing_settings(key,value) VALUES (?,?)",
            (key, value),
        )
    return slots


def _seed_historical_reports(
    connection: sqlite3.Connection,
    exports: dict[str, list[bytes]],
    slots: list[dict[str, Any]],
) -> None:
    if not slots:
        return
    for row in _decoded(exports, "C6"):
        legacy_key = f"{row['shop_code']:02X}{row['unit_code']:02X}{row['variable_key']}"
        report_code = REPORT_CODES.get(legacy_key)
        shift_index = int(row["shift"])
        if report_code is None or not 1 <= shift_index <= len(slots):
            continue
        if row["value"] is None:
            continue
        slot = slots[shift_index - 1]
        year = _full_year(int(row["year"]))
        month = int(row["month"])
        day = int(row["day"])
        start = int(slot["start_minute"])
        end = int(slot["end_minute"])
        if start == end:
            continue
        period_start = _epoch(year, month, day, start)
        period_end = _epoch(year, month, day, end)
        if end < start:
            period_end += 24 * 60 * 60
        values = {
            "report_code": report_code,
            "legacy_key": legacy_key,
            "year": year,
            "month": month,
            "day": day,
            "shift": shift_index,
            "start_minute": start,
            "end_minute": end,
            "value": float(row["value"]),
            # C6 has no sample counter.  Zero is an explicit unknown, not a
            # fabricated measurement count.
            "sample_count": 0,
            "period_start": period_start,
            "period_end": period_end,
        }
        columns = ",".join(values)
        placeholders = ",".join(f":{column}" for column in values)
        connection.execute(
            f"INSERT OR REPLACE INTO shift_reports ({columns}) VALUES ({placeholders})",
            values,
        )


def validate_demo_exports(exports: dict[str, list[bytes]]) -> None:
    """Reject an incomplete demo before the destination DB is touched."""
    passports = {row["tag_key"] for row in _decoded(exports, "G8")}
    missing_profiles = [
        f"{tag.code} ({tag.legacy_key})"
        for tag in DEMO_TAGS
        if not tag.discrete and tag.legacy_key and tag.legacy_key not in passports
    ]
    if missing_profiles:
        raise ValueError(
            "demo G8 export is missing analog profiles: " + ", ".join(missing_profiles)
        )

    timing = _decoded(exports, "G1")
    if not timing:
        raise ValueError("demo G1 export is empty; a shift schedule is required")
    row = timing[0]
    try:
        shifts = int(row["shifts"])
        starts = json.loads(row["s_b_m_json"])
        ends = json.loads(row["s_t_m_json"])
        retention_days = int(row["days"])
    except (TypeError, ValueError) as error:
        raise ValueError(f"invalid demo G1 schedule: {error}") from error
    if (
        shifts <= 0
        or not isinstance(starts, list)
        or not isinstance(ends, list)
        or len(starts) != shifts
        or len(ends) != shifts
        or all(int(start) == int(end) for start, end in zip(starts, ends))
        or retention_days <= 0
    ):
        raise ValueError("demo G1 must contain a non-empty valid schedule and retention")

    report_keys = {row["tag_key"] for row in _decoded(exports, "G10")}
    missing_reports = [
        f"{code} ({key})" for key, code in REPORT_CODES.items() if key not in report_keys
    ]
    if missing_reports:
        raise ValueError(
            "demo G10 export is missing computed profiles: " + ", ".join(missing_reports)
        )


def seed_processing(
    connection: sqlite3.Connection, exports: dict[str, list[bytes]]
) -> None:
    """Seed the native processing vertical slice from validated demo exports."""

    _seed_profiles(connection, exports)
    _seed_computed(connection, exports)
    slots = _seed_schedule(connection, exports)
    _seed_historical_reports(connection, exports, slots)
