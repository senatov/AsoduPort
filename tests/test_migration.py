from __future__ import annotations

import sqlite3
import struct
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

from asodu_migration.layouts import SPECS  # noqa: E402
from asodu_migration.service import MigrationOptions, migrate  # noqa: E402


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

        result = migrate(self.options(output, report, demo=True))

        self.assertTrue(result.report["demo_enabled"])
        self.assertEqual(result.report["runtime_rows"]["tags"], 8)
        self.assertEqual(result.report["runtime_rows"]["current_values"], 0)
        self.assertEqual(result.report["runtime_rows"]["archive_values"], 0)
        self.assertTrue(report.is_file())


if __name__ == "__main__":
    unittest.main()
