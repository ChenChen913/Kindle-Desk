"""Offline book launch tests. Fixture substitutes private directory and mock UI."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SH = os.environ.get("CLOCK_CHECK_SH") or shutil.which("sh")


class Preview(unittest.TestCase):
    def setUp(self):
        self.assertTrue(SH, "Set CLOCK_CHECK_SH to a POSIX shell")
        src = ROOT / "device/DeskClock.sh"
        text = src.read_bytes().decode("ascii")
        self.assertTrue(text.startswith("#!/bin/sh\n"))
        self.assertNotIn("\r", text)
        self.assertTrue(text.endswith("\n"))
        subprocess.run([SH, "-n", str(src)], check=True)
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dir = Path(tmp.name)
        text = text.replace("/mnt/us/DeskClock", "./DeskClock").replace("sleep 3", ":")
        self.assertNotIn("/mnt/us", text)
        (self.dir / "check.sh").write_bytes(text.encode("ascii"))
        self.clock = self.dir / "DeskClock"
        self.clock.mkdir()
        self.report = self.clock / "preview.txt"

    def install(self, script):
        app = self.clock / "clock-preview"
        app.write_bytes(("#!/bin/sh\n" + script + "\n").encode("ascii"))
        app.chmod(0o755)

    def launch(self):
        return subprocess.run([SH, "./check.sh"], cwd=self.dir, timeout=8, text=True,
                              capture_output=True, env=dict(os.environ, DISPLAY="nonlocal:5"))

    def test_local_and_repeat(self):
        self.install('test "$DISPLAY" = ":0" || exit 99\necho exit=close\necho private >&2')
        for i in (1, 2):
            result = self.launch()
            self.assertEqual(result.returncode, 0)
            log = self.report.read_text()
            self.assertNotIn("private", log)
            self.assertEqual(log.count("exit=close\nstatus=0\n"), i)

    def test_timer_book(self):
        src = ROOT / "device/DeskTimer.sh"
        text = src.read_bytes().decode("utf-8")
        self.assertIn("# Icon: /mnt/us/DeskClock/timer.png\n", text)
        self.assertNotIn("\r", text)
        subprocess.run([SH, "-n", str(src)], check=True)
        text = text.replace("/mnt/us/DeskClock", "./DeskClock").replace("sleep 3", ":")
        self.assertNotIn("/mnt/us", text)
        (self.dir / "check.sh").write_bytes(text.encode("utf-8"))
        self.install('test "$DISPLAY" = ":0" && test "$#" = 1 && test "$1" = --timer || exit 99\necho entry=timer')
        self.assertEqual(self.launch().returncode, 0)
        self.assertIn("entry=timer\nstatus=0", self.report.read_text())

    def test_notes_book(self):
        src = ROOT / "device/DailyNotes.sh"
        text = src.read_bytes().decode("utf-8")
        self.assertIn("# Icon: /mnt/us/DeskClock/notes.png\n", text)
        self.assertNotIn("\r", text)
        subprocess.run([SH, "-n", str(src)], check=True)
        text = text.replace("/mnt/us/DeskClock", "./DeskClock").replace("sleep 3", ":")
        self.assertNotIn("/mnt/us", text)
        (self.dir / "check.sh").write_bytes(text.encode("utf-8"))
        self.install('test "$#" = 1 && test "$1" = --notes || exit 99\necho entry=notes')
        self.assertEqual(self.launch().returncode, 0)
        self.assertIn("entry=notes\nstatus=0", self.report.read_text())

    def test_missing(self):
        self.assertEqual(self.launch().returncode, 1)
        self.assertIn("program=unavailable", self.report.read_text())

    def test_window_error(self):
        self.install("echo display=unavailable\nexit 3")
        self.assertEqual(self.launch().returncode, 3)
        self.assertIn("display=unavailable\nstatus=3", self.report.read_text())


if __name__ == "__main__":
    unittest.main()
