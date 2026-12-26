"""Run the clock check in an isolated fixture with a mock FBInk binary."""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SH = os.environ.get("CLOCK_CHECK_SH") or shutil.which("sh")
APP = ROOT / "device" / "ClockCheck.sh"


class Check(unittest.TestCase):
    def setUp(self):
        data = APP.read_bytes()
        self.assertTrue(data.startswith(b"#!/bin/sh\n"))
        self.assertNotIn(b"\r", data)
        self.assertTrue(data.endswith(b"\n"))
        self.assertTrue(SH, "Set CLOCK_CHECK_SH to a POSIX shell")
        subprocess.run([SH, "-n", str(APP)], check=True)
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.work = Path(folder.name)
        script = data.decode("ascii").replace("/mnt/us/", "./").replace("sleep 8\n", ":\n")
        self.assertNotIn("/mnt/us/", script)
        (self.work / "probe.sh").write_bytes(script.encode("ascii"))
        self.clockdir = self.work / "DeskClock"
        self.clockdir.mkdir()
        self.result = self.clockdir / "clock-check.txt"
        self.tool = self.work / "libkh" / "bin" / "fbink"
        self.tool.parent.mkdir(parents=True)

    def mock(self, body):
        self.tool.write_bytes(("#!/bin/sh\n" + body + "\n").encode("ascii"))
        self.tool.chmod(0o755)

    def execute(self):
        return subprocess.run([SH, "./probe.sh"], cwd=self.work, check=True, timeout=10,
                              text=True, capture_output=True).stdout

    def test_present(self):
        self.mock("""[ "$1" = "-q" ] && [ "$2" = "-e" ] || exit 2
printf '%s' 'viewWidth=993;screenWidth=1072;screenHeight=1448;BPP=8;'""")
        for count in (1, 2):
            out = self.execute()
            self.assertIn("Launcher OK", out)
            self.assertIn("Screen 1072 x 1448", out)
            self.assertIn("Result saved", out)
            self.assertEqual(self.result.read_text().count("1072 x 1448"), count)

    def test_no_screen_data(self):
        self.assertIn("Screen unavailable", self.execute())
        self.mock("exit 1")
        self.assertIn("Screen unavailable", self.execute())
        self.mock("""printf '%s' 'screenWidth=7;screenHeight=invalid;deviceName=private;'""")
        self.assertIn("Screen unavailable", self.execute())
        self.assertNotIn("private", self.result.read_text())

    def test_no_folder(self):
        self.clockdir.rmdir()
        self.assertIn("Result not saved", self.execute())
        self.assertFalse(self.result.exists())


if __name__ == "__main__":
    unittest.main()
