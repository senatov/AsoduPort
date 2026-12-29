from __future__ import annotations

import os
import sqlite3
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import asodu_migration.service as migration_service  # noqa: E402
from asodu_migration.demo import DEMO_TAGS, seed_demo  # noqa: E402
from asodu_migration.layouts import G8_FLOATS, SPECS  # noqa: E402
from asodu_migration.processing import REPORT_CODES, seed_processing  # noqa: E402
from asodu_migration.service import MigrationOptions, migrate  # noqa: E402


def make_g8(tag_key: str) -> bytes:
    raw = bytearray(98)
    raw[0:4] = bytes.fromhex(tag_key)
    raw[7] = 0x84
    values = {name: 0.0 for name in G8_FLOATS}
    values.update(hbk=10.24, hbe=100.0, k_ftr=0.6)
    for index, name in enumerate(G8_FLOATS):
        struct.pack_into("<f", raw, 8 + index * 4, values[name])
    struct.pack_into("<h", raw, 92, 1)
    struct.pack_into("<h", raw, 94, 1)
    struct.pack_into("<h", raw, 96, 200)
    return bytes(raw)


def make_g10(report_key: str, base_key: str) -> bytes:
    raw = bytearray(23)
    raw[0:4] = bytes.fromhex(report_key)
    base = bytes.fromhex(base_key)
    raw[4:6] = base[0:2]
    raw[6:8] = base[2:4]
    struct.pack_into("<h", raw, 8, 1)
    raw[10] = 0xF4
    struct.pack_into("<f", raw, 11, 0.0)
    struct.pack_into("<f", raw, 15, 100.0)
    struct.pack_into("<h", raw, 19, 1)
    struct.pack_into("<h", raw, 21, 10)
    return bytes(raw)


def make_g1() -> bytes:
    raw = bytearray(104)
    struct.pack_into("<h", raw, 0, 60)
    struct.pack_into("<h", raw, 2, 5)
    struct.pack_into("<5h", raw, 4, 910, 915, 920, 925, 930)
    struct.pack_into("<5h", raw, 14, 915, 920, 925, 930, 935)
    return bytes(raw)


def save_records(records: list[bytes]) -> bytes:
    return b"".join(
        str(len(record)).encode("ascii") + b"," + record + b"\r\n"
        for record in records
    ) + b"\x1a"


def write_complete_demo_exports(directory: Path) -> None:
    for name in SPECS:
        (directory / f"{name}.SAV").write_bytes(b"\x1a")
    analog = [tag for tag in DEMO_TAGS if not tag.discrete and tag.legacy_key]
    (directory / "G8.SAV").write_bytes(
        save_records([make_g8(tag.legacy_key) for tag in analog])
    )
    base_keys = {
        "R-101": "01040004",
        "R-102": "01040004",
        "R-103": "01040006",
        "R-104": "01040007",
        "R-105": "0104001D",
    }
    (directory / "G10.SAV").write_bytes(
        save_records([
            make_g10(key, base_keys[code]) for key, code in REPORT_CODES.items()
        ])
    )
    (directory / "G1.SAV").write_bytes(save_records([make_g1()]))


class LayoutTests(unittest.TestCase):
    def test_c2_position_is_a_word_and_alarm_is_separate(self) -> None:
        raw = bytearray(24)
        raw[0:4] = b"\x01\x04\x00\x01"
        struct.pack_into("<h", raw, 17, 0x1234)
        raw[19] = 3
        struct.pack_into("<f", raw, 20, 12.5)

        decoded = SPECS["C2"].decode(bytes(raw))

        self.assertEqual(decoded["archive_position"], 0x1234)
        self.assertEqual(decoded["alarm"], 3)
        self.assertEqual(decoded["diagram_value"], 12.5)
        self.assertNotIn("init_archive", decoded)

    def test_g8_variable_key_and_acquisition_pass_do_not_overlap(self) -> None:
        raw = bytearray(98)
        raw[0:4] = b"\x01\x04\x00\x2a"
        raw[4:8] = b"\x07\x08\x09\x84"

        decoded = SPECS["G8"].decode(bytes(raw))

        self.assertEqual(decoded["tag_key"], "0104002A")
        self.assertEqual(decoded["variable_key"], "002A")
        self.assertEqual(
            (decoded["port"], decoded["comm"], decoded["chan"], decoded["sign"]),
            (7, 8, 9, 0x84),
        )
        self.assertNotIn("on_off", decoded)
        self.assertNotIn("tries", decoded)

    def test_g11_key_is_not_split_into_io_columns(self) -> None:
        raw = bytearray(22)
        struct.pack_into("<h", raw, 0, 8)
        raw[2:6] = b"\x01\x04\x00\x02"
        raw[6] = ord("a")

        decoded = SPECS["G11"].decode(bytes(raw))

        self.assertEqual(decoded["tag_key"], "01040002")
        for misleading_field in ("port", "comm", "chan", "sign"):
            self.assertNotIn(misleading_field, decoded)

    def test_spec_rejects_wrong_record_length(self) -> None:
        with self.assertRaises(ValueError):
            SPECS["C2"].decode(bytes(23))

    def test_remaining_runtime_widths_are_explicit(self) -> None:
        c4 = bytearray(23)
        struct.pack_into("<i", c4, 17, 0x12345678)
        struct.pack_into("<h", c4, 21, -2)
        self.assertEqual(SPECS["C4"].decode(bytes(c4))["average_count"], 0x12345678)
        self.assertEqual(SPECS["C4"].decode(bytes(c4))["archive_position"], -2)

        c5 = bytearray(15)
        struct.pack_into("<h", c5, 13, 0x1234)
        self.assertEqual(SPECS["C5"].decode(bytes(c5))["archive_position"], 0x1234)

        c6 = bytearray(12)
        c6[6:8] = b"\x12\x34"
        struct.pack_into("<f", c6, 8, 9.25)
        decoded_c6 = SPECS["C6"].decode(bytes(c6))
        self.assertEqual(decoded_c6["variable_key"], "1234")
        self.assertEqual(decoded_c6["value"], 9.25)

    def test_g4_g6_g7_and_g10_use_their_packed_offsets(self) -> None:
        g4 = bytearray(31)
        g4[20:28] = b"mel_01  "
        struct.pack_into("<h", g4, 28, 12)
        g4[30] = 1
        decoded_g4 = SPECS["G4"].decode(bytes(g4))
        self.assertEqual(decoded_g4["slide_code"], 12)
        self.assertEqual(decoded_g4["background_code"], 1)

        g6 = bytearray(8)
        g6[0:8] = b"\x08\x00\x01\x04\x00\x02\x06\x02"
        decoded_g6 = SPECS["G6"].decode(bytes(g6))
        self.assertEqual(decoded_g6["variable_key"], "0002")
        self.assertEqual((decoded_g6["all_nums"], decoded_g6["dec_nums"]), (6, 2))

        g7 = bytearray(5)
        g7[0:3] = b"\x01\x02\x01"
        struct.pack_into("<h", g7, 3, 8)
        self.assertEqual(SPECS["G7"].decode(bytes(g7))["tries"], 8)

        g10 = bytearray(23)
        g10[0:4] = b"\x01\x04\x00\x09"
        g10[4:6] = b"\x01\x04"
        g10[6:8] = b"\x00\x01"
        struct.pack_into("<h", g10, 8, 3)
        g10[10] = 0x84
        struct.pack_into("<f", g10, 11, 1.5)
        struct.pack_into("<f", g10, 15, 2.5)
        struct.pack_into("<h", g10, 19, 4)
        struct.pack_into("<h", g10, 21, 200)
        decoded_g10 = SPECS["G10"].decode(bytes(g10))
        self.assertEqual(decoded_g10["analog_key"], "0001")
        self.assertEqual(decoded_g10["flags"], 0x84)
        self.assertEqual((decoded_g10["lrb"], decoded_g10["hrb"]), (1.5, 2.5))
        self.assertEqual((decoded_g10["count_arc"], decoded_g10["depth_arc"]), (4, 200))

    def test_dictionary_lengths_come_from_exports_not_host_sizeof(self) -> None:
        d03 = bytearray(11)
        d03[0] = 7
        d03[1:11] = b"0123456789"
        self.assertEqual(SPECS["D03"].decode(bytes(d03))["name"], "0123456789")

        d04 = bytearray(17)
        d04[2:17] = b"A" * 15
        self.assertEqual(SPECS["D04"].decode(bytes(d04))["name"], "A" * 15)

        d05 = bytearray(22)
        d05[2:22] = b"B" * 20
        self.assertEqual(SPECS["D05"].decode(bytes(d05))["name"], "B" * 20)

        d07 = bytearray(17)
        d07[2:17] = b"C" * 15
        self.assertEqual(SPECS["D07"].decode(bytes(d07))["name"], "C" * 15)

    def test_g1_preserves_the_complete_tail(self) -> None:
        raw = bytearray(104)
        raw[80:86] = b"ABCDEF"
        raw[86:104] = bytes(range(18))
        decoded = SPECS["G1"].decode(bytes(raw))
        self.assertEqual(decoded["fl_save"], b"ABCDEF")
        self.assertEqual(decoded["reserved"], bytes(range(18)))


class ProcessingSeedTests(unittest.TestCase):
    def test_processing_seed_uses_keys_flags_schedule_and_full_years(self) -> None:
        exports = {name: [] for name in SPECS}

        g8 = bytearray(98)
        g8[0:4] = b"\x01\x04\x00\x1d"
        g8[7] = 0x84
        values = {name: 0.0 for name in G8_FLOATS}
        values.update(hbk=10.24, hbe=100.0, k_ftr=0.6)
        for index, name in enumerate(G8_FLOATS):
            struct.pack_into("<f", g8, 8 + index * 4, values[name])
        struct.pack_into("<h", g8, 92, 1)
        struct.pack_into("<h", g8, 94, 1)
        struct.pack_into("<h", g8, 96, 200)
        exports["G8"].append(bytes(g8))

        g10 = bytearray(23)
        g10[0:4] = b"\x01\x04\x00\x25"
        g10[4:6] = b"\x01\x04"
        g10[6:8] = b"\x00\x1d"
        struct.pack_into("<h", g10, 8, 1)
        g10[10] = 0xF4
        struct.pack_into("<f", g10, 11, 0.0)
        struct.pack_into("<f", g10, 15, 100.0)
        struct.pack_into("<h", g10, 19, 1)
        struct.pack_into("<h", g10, 21, 10)
        exports["G10"].append(bytes(g10))

        g1 = bytearray(104)
        struct.pack_into("<h", g1, 0, 60)
        struct.pack_into("<h", g1, 2, 5)
        struct.pack_into("<5h", g1, 4, 910, 915, 920, 925, 930)
        struct.pack_into("<5h", g1, 14, 915, 920, 925, 930, 935)
        exports["G1"].append(bytes(g1))

        c6 = bytearray(12)
        c6[0:6] = bytes((95, 3, 1, 1, 1, 4))
        c6[6:8] = b"\x00\x25"
        struct.pack_into("<f", c6, 8, 12.5)
        exports["C6"].append(bytes(c6))

        connection = sqlite3.connect(":memory:")
        connection.executescript((ROOT / "data" / "schema.sql").read_text(encoding="utf-8"))
        seed_demo(connection, exports)
        seed_processing(connection, exports)

        profile = connection.execute(
            "SELECT tag_code,legacy_key,hbk,hbe,k_ftr,regulation_low,regulation_high "
            "FROM processing_profiles"
        ).fetchone()
        self.assertEqual(profile[:2], ("X-101", "0104001D"))
        for actual, expected in zip(profile[2:], (10.24, 100.0, 0.6, 35.0, 60.0)):
            self.assertAlmostEqual(actual, expected, places=5)
        computed = connection.execute(
            "SELECT report_code,base_tag_code,mode,legacy_flags,archive_depth "
            "FROM computed_profiles"
        ).fetchone()
        self.assertEqual(computed, ("R-105", "X-101", "average", 0xF4, 10))
        self.assertEqual(connection.execute("SELECT COUNT(*) FROM shift_schedule").fetchone()[0], 5)
        report = connection.execute(
            "SELECT report_code,year,month,day,shift,value,sample_count "
            "FROM shift_reports"
        ).fetchone()
        self.assertEqual(report, ("R-105", 1995, 3, 1, 1, 12.5, 0))
        self.assertEqual(
            connection.execute(
                "SELECT value FROM processing_settings WHERE key='shift_retention_days'"
            ).fetchone()[0],
            "60",
        )
        connection.close()


class MigrationFailureTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.exports = self.root / "exports"
        self.exports.mkdir()
        for name in SPECS:
            (self.exports / f"{name}.SAV").write_bytes(b"\x1a")

    def tearDown(self) -> None:
        self.temporary.cleanup()

    def options(self, output: Path, report: Path | None = None, demo: bool = False) -> MigrationOptions:
        return MigrationOptions(
            export_dir=self.exports,
            output=output,
            report=report,
            demo=demo,
        )

    def test_report_error_before_commit_preserves_old_database(self) -> None:
        output = self.root / "asodu.db"
        output.write_bytes(b"old-database")
        blocker = self.root / "not-a-directory"
        blocker.write_text("blocker", encoding="utf-8")

        with self.assertRaises(OSError):
            migrate(self.options(output, blocker / "report.json"))

        self.assertEqual(output.read_bytes(), b"old-database")

    def test_report_rename_error_after_commit_is_an_explicit_warning(self) -> None:
        output = self.root / "asodu.db"
        output.write_bytes(b"old-database")
        report_directory = self.root / "report-target"
        report_directory.mkdir()

        result = migrate(self.options(output, report_directory))

        self.assertIsNotNone(result.warning)
        connection = sqlite3.connect(output)
        self.assertEqual(connection.execute("PRAGMA integrity_check").fetchone()[0], "ok")
        connection.close()

    def test_demo_choice_and_native_row_counts_are_reported(self) -> None:
        output = self.root / "asodu.db"
        report = self.root / "report.json"
        write_complete_demo_exports(self.exports)

        result = migrate(self.options(output, report, demo=True))

        self.assertTrue(result.report["demo_enabled"])
        self.assertEqual(result.report["schema_version"], 3)
        self.assertEqual(result.report["runtime_rows"]["tags"], 9)
        self.assertEqual(result.report["runtime_rows"]["current_values"], 0)
        self.assertEqual(result.report["runtime_rows"]["archive_values"], 0)
        self.assertEqual(result.report["runtime_rows"]["processing_profiles"], 6)
        self.assertEqual(result.report["runtime_rows"]["computed_profiles"], 5)
        self.assertEqual(result.report["runtime_rows"]["shift_schedule"], 5)
        self.assertTrue(report.is_file())

    def test_incomplete_demo_preserves_destination_and_report(self) -> None:
        output = self.root / "asodu.db"
        report = self.root / "report.json"
        output.write_bytes(b"old-database")
        report.write_bytes(b"old-report")

        with self.assertRaisesRegex(ValueError, "G8"):
            migrate(self.options(output, report, demo=True))

        self.assertEqual(output.read_bytes(), b"old-database")
        self.assertEqual(report.read_bytes(), b"old-report")

    def test_partial_demo_processing_exports_are_rejected(self) -> None:
        output = self.root / "asodu.db"
        analog = [tag for tag in DEMO_TAGS if not tag.discrete and tag.legacy_key]
        cases = (
            ("G8", save_records([make_g8(tag.legacy_key) for tag in analog[:-1]]), "X-101"),
            ("G1", b"\x1a", "G1"),
            ("G10", b"\x1a", "G10"),
        )
        for name, contents, message in cases:
            with self.subTest(name=name):
                write_complete_demo_exports(self.exports)
                (self.exports / f"{name}.SAV").write_bytes(contents)
                output.write_bytes(b"old-database")
                with self.assertRaisesRegex(ValueError, message):
                    migrate(self.options(output, demo=True))
                self.assertEqual(output.read_bytes(), b"old-database")

    def test_output_cannot_overwrite_schema_input(self) -> None:
        schema = self.root / "schema.sql"
        original = (ROOT / "data" / "schema.sql").read_bytes()
        schema.write_bytes(original)
        with mock.patch.object(migration_service, "SCHEMA", schema):
            with self.assertRaisesRegex(ValueError, "migration input"):
                migrate(self.options(schema))
        self.assertEqual(schema.read_bytes(), original)

    def test_report_cannot_overwrite_export_input(self) -> None:
        output = self.root / "asodu.db"
        export = self.exports / "G8.SAV"
        original = export.read_bytes()
        with self.assertRaisesRegex(ValueError, "migration input"):
            migrate(self.options(output, export))
        self.assertEqual(export.read_bytes(), original)
        self.assertFalse(output.exists())

    def test_output_cannot_overwrite_fcr_input(self) -> None:
        fcr_dir = self.root / "fcr"
        fcr_dir.mkdir()
        for name in SPECS:
            (fcr_dir / f"{name}.BTR").write_bytes(f"{name}-sentinel".encode())
        output = fcr_dir / "G8.BTR"
        original = output.read_bytes()
        options = MigrationOptions(
            export_dir=self.exports,
            output=output,
            fcr_dir=fcr_dir,
        )
        with self.assertRaisesRegex(ValueError, "migration input"):
            migrate(options)
        self.assertEqual(output.read_bytes(), original)

    def test_hard_link_report_alias_is_rejected(self) -> None:
        output = self.root / "asodu.db"
        report = self.root / "report.json"
        output.write_bytes(b"old-database")
        os.link(output, report)

        with self.assertRaisesRegex(ValueError, "different files"):
            migrate(self.options(output, report))

        self.assertEqual(output.read_bytes(), b"old-database")
        self.assertEqual(report.read_bytes(), b"old-database")

    @unittest.skipUnless(sys.platform == "darwin", "macOS case-folded path check")
    def test_case_alias_is_rejected_before_replacement(self) -> None:
        output = self.root / "asodu.db"
        report = self.root / "ASODU.DB"
        output.write_bytes(b"old-database")

        with self.assertRaisesRegex(ValueError, "different files"):
            migrate(self.options(output, report))

        self.assertEqual(output.read_bytes(), b"old-database")

    def test_existing_wal_sidecar_fails_closed(self) -> None:
        output = self.root / "asodu.db"
        sidecar = Path(f"{output}-wal")
        output.write_bytes(b"old-database")
        sidecar.write_bytes(b"wal-sentinel")

        with self.assertRaisesRegex(ValueError, "sidecar"):
            migrate(self.options(output))

        self.assertEqual(output.read_bytes(), b"old-database")
        self.assertEqual(sidecar.read_bytes(), b"wal-sentinel")


if __name__ == "__main__":
    unittest.main()
