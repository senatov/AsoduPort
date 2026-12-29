"""Explicit, editable demo mappings and native-history seeding.

The T-101-style names are demo labels, not claims about tags that existed in
1995. Legacy keys are mappings chosen for this demonstration and remain visible
in ``tags.legacy_key`` and ``tags.map_source``.
"""

from __future__ import annotations

import sqlite3
from dataclasses import dataclass

from .binary import f32, finite, key, s32


@dataclass(frozen=True)
class DemoTag:
    code: str
    name: str
    legacy_key: str | None
    low_limit: float
    high_limit: float
    discrete: bool = False
    alarm_when_on: bool = False

    def __post_init__(self) -> None:
        if not self.code or not self.name:
            raise ValueError("demo tag code and name must be non-empty")
        if self.low_limit >= self.high_limit:
            raise ValueError(f"{self.code}: low_limit must be below high_limit")


DEMO_TAGS = (
    DemoTag("T-101", "Reactor temperature", "01040001", 60.0, 85.0),
    DemoTag("P-101", "Reactor pressure", "01040002", 3.0, 5.5),
    DemoTag("F-101", "Feed flow", "01040004", 80.0, 160.0),
    DemoTag("L-101", "Tank level", "01040006", 40.0, 80.0),
    DemoTag("V-101", "Pump vibration", "01040007", 0.0, 4.0),
    DemoTag("X-101", "Auxiliary process value", "0104001D", 35.0, 60.0),
    DemoTag("M-101", "Pump M-101 running", None, 0.0, 1.0, True),
    DemoTag("M-102", "Pump M-102 running", None, 0.0, 1.0, True),
    DemoTag("AL-01", "Emergency stop loop", None, 0.0, 1.0, True, True),
)


def seed_demo(
    connection: sqlite3.Connection, exports: dict[str, list[bytes]]
) -> None:
    """Seed demo tags and history from matching legacy analog keys."""
    for tag in DEMO_TAGS:
        connection.execute(
            "INSERT INTO tags "
            "(code,name,legacy_key,low_limit,high_limit,discrete,alarm_when_on,map_source) "
            "VALUES (?,?,?,?,?,?,?,?)",
            (
                tag.code,
                tag.name,
                tag.legacy_key,
                tag.low_limit,
                tag.high_limit,
                int(tag.discrete),
                int(tag.alarm_when_on),
                "legacy-key-demo" if tag.legacy_key else "demo-only",
            ),
        )

    # Seed native current/archive tables from matching legacy analog keys.
    # This gives the first launch real history instead of an empty plot.
    for tag in DEMO_TAGS:
        if not tag.legacy_key or tag.discrete:
            continue
        current = [
            row for row in exports["C2"] if key(row, 0, 4) == tag.legacy_key
        ]
        if current:
            row = max(current, key=lambda item: s32(item, 8))
            value = finite(f32(row, 4))
            if value is not None:
                connection.execute(
                    "INSERT INTO current_values "
                    "(tag_code,value,low_limit,high_limit,discrete,alarm,simulation_time,sampled_at) "
                    "VALUES (?,?,?,?,?,?,?,?)",
                    (
                        tag.code,
                        value,
                        tag.low_limit,
                        tag.high_limit,
                        0,
                        int(value < tag.low_limit or value > tag.high_limit),
                        0.0,
                        float(s32(row, 8)),
                    ),
                )
        for row in exports["C5"]:
            if key(row, 0, 4) != tag.legacy_key:
                continue
            value = finite(f32(row, 4))
            if value is None:
                continue
            connection.execute(
                "INSERT INTO archive_values "
                "(tag_code,value,alarm,simulation_time,sampled_at) VALUES (?,?,?,?,?)",
                (
                    tag.code,
                    value,
                    int(value < tag.low_limit or value > tag.high_limit),
                    0.0,
                    float(s32(row, 8)),
                ),
            )
