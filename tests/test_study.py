"""The library shell may launch exactly one selected tool after a normal exit."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SH = os.environ.get("CLOCK_CHECK_SH") or shutil.which("sh")


class StudyLaunch(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.work = Path(folder.name)
        src = (ROOT/"device/DeskStudy.sh").read_bytes().decode("utf8")
        self.assertTrue(src.startswith("#!/bin/sh\n# Name: 日用工具\n"))
        self.assertNotIn("\r", src)
        self.assertIn("# Icon: /mnt/us/DeskClock/study.png\n", src)
        subprocess.run([SH, "-n", str(ROOT/"device/DeskStudy.sh")], check=True)
        self.app = self.work/"DeskClock"
        self.app.mkdir()
        (self.work/"launch.sh").write_bytes(src.replace("/mnt/us/DeskClock", "./DeskClock").encode())
        self.bin = self.app/"clock-preview"
        self.bin.write_bytes(b'#!/bin/sh\nprintf "<%s>\\n" "$*" >>calls\n'
                             b'if [ "$1" = --study ]; then exit "$CODE"; fi\nexit 0\n')
        self.bin.chmod(0o755)

    def launch(self, code):
        return subprocess.run([SH, "launch.sh", "--ignored"], cwd=self.work,
                              env=dict(os.environ,CODE=str(code)), capture_output=True).returncode

    def test_switch(self):
        for code, expected in ((31,"<>"), (32,"<--timer>"), (33,"<--notes>")):
            self.assertEqual(self.launch(code), 0)
            calls = self.work/"calls"
            self.assertEqual(calls.read_text().splitlines(), ["<--study>", expected])
            calls.unlink()

    def test_exit_or_failure(self):
        for code in (0, 1, 16, 30, 34, 137):
            self.assertEqual(self.launch(code),code)
        self.assertEqual((self.work/"calls").read_text().splitlines(),["<--study>"]*6)

    def test_missing(self):
        self.bin.unlink()
        self.assertEqual(self.launch(0),1)
        self.assertFalse((self.work/"calls").exists())
