"""Use only a temporary synthetic DeskClock folder."""
import tempfile
from pathlib import Path
import unittest

from storage_report import report


class StorageTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name).resolve() / "DeskClock"
        self.folder.mkdir()
        (self.folder / "clock-preview").write_bytes(b"app")

    def test_counts_and_boundaries(self):
        p = self.folder
        (p / "backup-v1").mkdir()
        (p / "backup-v1" / "book").write_bytes(b"old")
        (p / "clock-v1.bak").write_bytes(b"bak")
        (p / "weather-1234567890abcdef.dat").write_bytes(bytes(61))
        (p / "notes-20260101.cfg").write_bytes(bytes(23))
        (p / "sentences-20260101.cfg").write_bytes(bytes(208))
        (p / "preview.txt").write_bytes(bytes(8193))
        (p / "tasks-20260101-01.txt").write_bytes(b"test")
        (p / "tasks.txt").write_bytes(b"pending")
        (p / "extra").mkdir()
        (p / "extra" / "hidden").write_bytes(b"do not scan")
        result = report(p, 8192)
        self.assertEqual(result["files"], 9)
        self.assertEqual(result["skipped_directories"], 1)
        groups = result["groups"]
        self.assertEqual(groups["daily_notes"]["estimated_file_allocation"], 16384)
        self.assertEqual(groups["logs"]["estimated_file_allocation"], 16384)
        self.assertEqual(groups["weather_by_place"]["bytes"], 61)
        self.assertEqual(groups["rollback"]["files"], 2)
        self.assertEqual(groups["archived_imports"]["bytes"], 4)
        self.assertEqual(groups["pending_import"]["bytes"], 7)
        self.assertNotIn("hidden", str(result))
        self.assertEqual((p / "tasks.txt").read_bytes(), b"pending")

    def test_reject_wrong_folder_or_unit(self):
        with self.assertRaises(ValueError):
            report(self.folder.parent)
        with self.assertRaises(ValueError):
            report(self.folder, 7000)
        self.assertNotIn("estimated_file_allocation", report(self.folder)["groups"]["other_keep"])

    def test_link(self):
        link = self.folder / "link"
        try:
            link.symlink_to(self.folder / "clock-preview")
        except OSError:
            self.skipTest("Symlinks unavailable on this host")
        with self.assertRaises(ValueError):
            report(self.folder)


if __name__ == "__main__":
    unittest.main()
