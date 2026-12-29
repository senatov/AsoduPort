"""Typed views of the original packed Btrieve record layouts.

This module is the only place that assigns semantic names to legacy byte
offsets. Raw records remain authoritative in ``legacy_records``; these views
are deliberately explicit about places where the old C++ names and the written
specification disagree. ``Spec.length`` is measured from authoritative exports,
not host C++ ``sizeof``; several old buffer declarations are larger than the
actual packed records.
"""

from __future__ import annotations

import struct
from dataclasses import dataclass
from typing import Any, Callable

from .binary import f32, finite, json_array, key, s16, s32, text


def decode_d03(raw: bytes) -> dict[str, Any]:
    return {"code": raw[0], "name": text(raw[1:11])}


def decode_d04(raw: bytes) -> dict[str, Any]:
    return {
        "shop_code": raw[0],
        "unit_code": raw[1],
        "name": text(raw[2:17]),
    }


def decode_variables(raw: bytes) -> dict[str, Any]:
    return {
        "line_code": raw[0],
        "variable_code": raw[1],
        "key_hex": key(raw, 0, 2),
        "name": text(raw[2:22]),
    }


def decode_d07(raw: bytes) -> dict[str, Any]:
    return {"panel_key": key(raw, 0, 2), "name": text(raw[2:17])}


def decode_g1(raw: bytes) -> dict[str, Any]:
    arrays = {}
    for name, offset in (
        ("s_b_m", 4),
        ("s_t_m", 14),
        ("h_b", 24),
        ("m_b", 34),
        ("h_t", 44),
        ("m_t", 54),
    ):
        arrays[name + "_json"] = json_array(struct.unpack_from("<5h", raw, offset))
    scalar_names = (
        "integr",
        "arch",
        "curr",
        "mnemo",
        "graf",
        "a_r_copy",
        "navigate",
        "report_drive_n",
    )
    result: dict[str, Any] = {
        "days": s16(raw, 0),
        "shifts": s16(raw, 2),
        **arrays,
    }
    for index, name in enumerate(scalar_names):
        result[name] = s16(raw, 64 + index * 2)
    result["fl_save"] = raw[80:86]
    # The original buffer is 104 bytes although its declared C struct accounts
    # for 98. Keep the complete remaining area instead of dropping six bytes.
    result["reserved"] = raw[86:104]
    return result


def decode_g4(raw: bytes) -> dict[str, Any]:
    return {
        "slide_name": text(raw[0:20]),
        "file_name": text(raw[20:28]),
        # The old field is named `color`, but as_init.cpp copies it to
        # Sld_Code; it is the slide code used by G11 (8..12 in this export).
        "slide_code": s16(raw, 28),
        # The logical record is 31 bytes; the original int back_gr declaration
        # overruns that logical length by one byte. Preserve the available byte
        # and the complete raw record rather than inventing the missing byte.
        "background_code": raw[30],
        "color_raw": raw[28:31],
    }


def decode_g6(raw: bytes) -> dict[str, Any]:
    return {
        "panel_key": key(raw, 0, 2),
        "shop_code": raw[2],
        "unit_code": raw[3],
        "variable_key": key(raw, 4, 2),
        "all_nums": raw[6],
        "dec_nums": raw[7],
    }


def decode_g7(raw: bytes) -> dict[str, Any]:
    return {
        "port": raw[0],
        "comm": raw[1],
        "on_off": raw[2],
        "tries": s16(raw, 3),
    }


G8_FLOATS = (
    "lbc",
    "hbc",
    "lrb",
    "hrb",
    "lsb",
    "hsb",
    "lbk",
    "hbk",
    "hbe",
    "lbe",
    "bkb",
    "bkc",
    "bkd",
    "bke",
    "cr_t",
    "cr_p",
    "acor",
    "bcor",
    "ccor",
    "dcor",
    "k_ftr",
)


def decode_g8(raw: bytes) -> dict[str, Any]:
    """Decode G8 as key[0:4] followed by the acquisition ``Pass`` at byte 4.

    as_acp.cpp and asod_gra.cpp both copy ``Pass_Rec`` from ``g8->dat.buf+4``.
    Consequently bytes 2..3 are KA (the variable key), not on_off/tries; the
    latter names in the old header are stale and are not used as typed fields.
    """
    result: dict[str, Any] = {
        "tag_key": key(raw, 0, 4),
        "shop_code": raw[0],
        "unit_code": raw[1],
        "variable_key": key(raw, 2, 2),
        "port": raw[4],
        "comm": raw[5],
        "chan": raw[6],
        "sign": raw[7],
    }
    for index, name in enumerate(G8_FLOATS):
        result[name] = finite(f32(raw, 8 + index * 4))
    result.update(
        {
            "count_max": s16(raw, 92),
            "archive_max": s16(raw, 94),
            "archive_depth": s16(raw, 96),
        }
    )
    return result


def decode_g10(raw: bytes) -> dict[str, Any]:
    return {
        "tag_key": key(raw, 0, 4),
        "shop_code": raw[0],
        "unit_code": raw[1],
        "variable_key": key(raw, 2, 2),
        "base_shop_code": raw[4],
        "base_unit_code": raw[5],
        "analog_key": key(raw, 6, 2),
        "count_obr": s16(raw, 8),
        "flags": raw[10],
        "lrb": finite(f32(raw, 11)),
        "hrb": finite(f32(raw, 15)),
        "count_arc": s16(raw, 19),
        "depth_arc": s16(raw, 21),
    }


def decode_g11(raw: bytes) -> dict[str, Any]:
    """Decode a mimic element without inventing independent I/O fields.

    Legacy UI copies bytes 2..5 as one four-byte C2 key (`Kod`). They are not
    separate port/comm/chan/sign values, despite stale names in as_btr.h.
    """
    return {
        "slide_code": s16(raw, 0),
        "tag_key": key(raw, 2, 4),
        "element_type": text(raw[6:7]),
        "x0": s16(raw, 7),
        "y0": s16(raw, 9),
        "x2": s16(raw, 11),
        "y2": s16(raw, 13),
        "color": s16(raw, 15),
        "r_meaning": raw[17],
        "reserved": raw[18:22],
    }


def decode_c2(raw: bytes) -> dict[str, Any]:
    """Decode current analog values using the spec's POS_AR/ALARM meanings.

    The acquisition code calls the 16-bit field at offset 17 `init_arch` and
    uses it as the archive position. The old C++ name `c_pos` at offset 19 is
    the one-byte ALARM/display-mode field in VS01C02. Both source bytes remain
    available in the raw record; the typed names below follow actual use/spec.
    """
    return {
        "tag_key": key(raw, 0, 4),
        "shop_code": raw[0],
        "unit_code": raw[1],
        "variable_key": key(raw, 2, 2),
        "value": finite(f32(raw, 4)),
        "sampled_at": s32(raw, 8),
        "flags": raw[12],
        "processing_counter": s16(raw, 13),
        "archive_counter": s16(raw, 15),
        "archive_position": s16(raw, 17),
        "alarm": raw[19],
        "diagram_value": finite(f32(raw, 20)),
    }


def decode_c3(raw: bytes) -> dict[str, Any]:
    return {
        "tag_key": key(raw, 0, 4),
        "shop_code": raw[0],
        "unit_code": raw[1],
        "variable_key": key(raw, 2, 2),
        "value": raw[4],
        "sampled_at": s32(raw, 5),
    }


def decode_c4(raw: bytes) -> dict[str, Any]:
    return {
        "tag_key": key(raw, 0, 4),
        "shop_code": raw[0],
        "unit_code": raw[1],
        "variable_key": key(raw, 2, 2),
        "value": finite(f32(raw, 4)),
        "sampled_at": s32(raw, 8),
        "flags": raw[12],
        "processing_counter": s16(raw, 13),
        "archive_counter": s16(raw, 15),
        "average_count": s32(raw, 17),
        "archive_position": s16(raw, 21),
    }


def decode_c5(raw: bytes) -> dict[str, Any]:
    return {
        "tag_key": key(raw, 0, 4),
        "shop_code": raw[0],
        "unit_code": raw[1],
        "variable_key": key(raw, 2, 2),
        "value": finite(f32(raw, 4)),
        "sampled_at": s32(raw, 8),
        "flags": raw[12],
        "archive_position": s16(raw, 13),
    }


def decode_c6(raw: bytes) -> dict[str, Any]:
    return {
        "year": raw[0],
        "month": raw[1],
        "day": raw[2],
        "shift": raw[3],
        "shop_code": raw[4],
        "unit_code": raw[5],
        "variable_key": key(raw, 6, 2),
        "value": finite(f32(raw, 8)),
    }


@dataclass(frozen=True)
class Spec:
    table: str
    length: int
    decoder: Callable[[bytes], dict[str, Any]]

    def decode(self, raw: bytes) -> dict[str, Any]:
        if len(raw) != self.length:
            raise ValueError(
                f"{self.table}: record length {len(raw)}, expected {self.length}"
            )
        return self.decoder(raw)


SPECS: dict[str, Spec] = {
    "C2": Spec("runtime_analog_current", 24, decode_c2),
    "C3": Spec("runtime_discrete_current", 9, decode_c3),
    "C4": Spec("runtime_report_current", 23, decode_c4),
    "C5": Spec("runtime_archive", 15, decode_c5),
    "C6": Spec("runtime_shift_reports", 12, decode_c6),
    "D03": Spec("dictionary_shops", 11, decode_d03),
    "D04": Spec("dictionary_units", 17, decode_d04),
    "D05": Spec("dictionary_variables", 22, decode_variables),
    "D06": Spec("dictionary_discrete_variables", 22, decode_variables),
    "D07": Spec("dictionary_panels", 17, decode_d07),
    "G1": Spec("config_timing", 104, decode_g1),
    "G4": Spec("config_slide_catalog", 31, decode_g4),
    "G6": Spec("config_panel_items", 8, decode_g6),
    "G7": Spec("config_multiplexers", 5, decode_g7),
    "G8": Spec("config_analog_passports", 98, decode_g8),
    "G10": Spec("config_computed_passports", 23, decode_g10),
    "G11": Spec("config_mimic_elements", 22, decode_g11),
}
