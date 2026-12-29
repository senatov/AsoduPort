"""Primitive, side-effect-free decoders for packed 16-bit DOS records."""

from __future__ import annotations

import json
import math
import struct
from typing import Iterable


def u16(raw: bytes, offset: int) -> int:
    return struct.unpack_from("<H", raw, offset)[0]


def s16(raw: bytes, offset: int) -> int:
    return struct.unpack_from("<h", raw, offset)[0]


def s32(raw: bytes, offset: int) -> int:
    return struct.unpack_from("<i", raw, offset)[0]


def f32(raw: bytes, offset: int) -> float:
    return struct.unpack_from("<f", raw, offset)[0]


def finite(value: float) -> float | None:
    """Keep non-finite legacy floats as NULL instead of invalid JSON/SQLite values."""
    return value if math.isfinite(value) else None


def key(raw: bytes, offset: int = 0, length: int = 4) -> str:
    return raw[offset : offset + length].hex().upper()


def text(raw: bytes) -> str:
    """Decode a fixed CP866 field without changing its internal bytes."""
    return raw.decode("cp866").rstrip("\x00 ")


def json_array(values: Iterable[int]) -> str:
    return json.dumps(list(values), ensure_ascii=False, separators=(",", ":"))
