"""Check the second book without connecting a device or opening a framebuffer."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
BOOK = ROOT / "device/ScreenCheck.sh"
SH = os.getenv("CLOCK_CHECK_SH") or shutil.which("sh")


class ScreenCheck(unittest.TestCase):
    def setUp(self):
        self.assertTrue(SH, "Set CLOCK_CHECK_SH to a POSIX shell")
        script = BOOK.read_bytes().decode("ascii")
        self.assertTrue(script.startswith("#!/bin/sh\n"))
        self.assertNotIn("\r", script)
        self.assertTrue(script.endswith("\n"))
        subprocess.run([SH, "-n", str(BOOK)], check=True)
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        script = (script.replace("/mnt/us/", "./")
                  .replace("/sys/class/graphics/fb0/mode", "./mode")
                  .replace("sleep 6\n", ":\n"))
        self.assertNotIn("/sys/", script)
        self.assertNotIn("/mnt/us", script)
        (self.root / "try.sh").write_bytes(script.encode("ascii"))
        self.dir = self.root / "DeskClock"
        self.dir.mkdir()
        self.native = self.dir / "screenprobe"
        self.fb = self.root / "libkh/bin/fbink"
        self.fb.parent.mkdir(parents=True)
        self.output = self.dir / "screen-check.txt"

    def mock(self, file, body):
        file.write_bytes(("#!/bin/sh\n" + body + "\n").encode("ascii"))
        file.chmod(0o755)

    def check_run(self):
        return subprocess.run([SH, "./try.sh"], cwd=self.root, text=True, check=True,
                              capture_output=True, timeout=10).stdout

    def test_two_runs(self):
        self.mock(self.fb, """[ "$1" = "-e" ] || exit 1
echo 'viewWidth=980;screenWidth=1072;screenHeight=1448;deviceName=hidden;'""")
        self.mock(self.native, "echo 1072x1448")
        (self.root / "mode").write_bytes(b"U:1072x1448p-85\n")
        for i in (1, 2):
            s = self.check_run()
            for field in ("native", "fbink", "mode"):
                self.assertIn(field + "=1072x1448\n", s)
            self.assertIn("Screen 1072x1448\nComplete\n", s)
            record = self.output.read_text()
            self.assertNotIn("hidden", record)
            self.assertEqual(record.count("Complete\n"), i)

    def test_fbink_error(self):
        self.mock(self.native, "echo 1072x1448")
        self.mock(self.fb, "echo hidden >&2; exit 127")
        s = self.check_run()
        self.assertIn("fbink=exit-127", s)
        self.assertIn("Screen 1072x1448", s)
        self.assertNotIn("hidden", self.output.read_text())

    def test_without_awk(self):
        script = self.root / "try.sh"
        script.write_bytes(script.read_bytes().replace(b"PATH=/usr/bin:/bin:/usr/sbin:/sbin", b"PATH=/no-tools"))
        self.mock(self.native, "echo ioctl-error-22; exit 2")
        self.mock(self.fb, "echo 'screenHeight=1072;screenWidth=1448;'")
        s = self.check_run()
        self.assertIn("awk=missing", s)
        self.assertIn("native=ioctl-error-22", s)
        self.assertIn("Screen 1448x1072", s)

    def test_bad_or_missing(self):
        s = self.check_run()
        self.assertIn("native=missing", s)
        self.assertIn("fbink=missing", s)
        self.assertIn("Screen unavailable", s)
        self.mock(self.fb, "echo 'screenWidth=1072;screenHeight=bad;deviceId=hidden;'")
        self.mock(self.native, "echo open-error-13; exit 1")
        (self.root / "mode").write_bytes(b"virtual:1088,3072\n")
        s = self.check_run()
        self.assertIn("native=open-error-13", s)
        self.assertIn("fbink=unrecognized", s)
        self.assertIn("Screen unavailable", s)
        self.assertNotIn("hidden", self.output.read_text())

    def test_disagreement(self):
        self.mock(self.native, "echo 1072x1448")
        self.mock(self.fb, "echo 'screenWidth=1448;screenHeight=1072;'")
        self.assertIn("Screen disagree", self.check_run())

    def test_mode_only(self):
        (self.root / "mode").write_bytes(b"D:1072x1448p-60\n")
        self.assertIn("Screen 1072x1448", self.check_run())


if __name__ == "__main__":
    unittest.main()
