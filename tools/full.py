"""Build and test daily-v37 from a clean public checkout on Windows. See docs/build.md."""
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def run(*args):
    print("\n>>>", *args, flush=True)
    flags = ["-B", "-X", "utf8"]
    if sys.flags.no_site:
        flags.append("-S")
    subprocess.run([sys.executable, *flags, *args], cwd=ROOT, check=True)


def main():
    if os.name != "nt" or not __debug__ or sys.version_info < (3, 12):
        raise SystemExit("Full reference pipeline requires Windows, Python 3.12+ and assertions enabled")
    os.environ["PYTHONUTF8"] = "1"
    os.environ["PYTHONDONTWRITEBYTECODE"] = "1"
    run("-m", "unittest", "discover", "-s", "tests", "-p", "test_*.py")
    run("tools/test_storage_report.py")
    for flags in ([], ["--host"], ["--test-arm"]):
        run("tools/build_static.py", *flags)
    run("tools/next/study_data.py", "--legacy")
    run("tools/check_core.py")
    run("tools/simulate.py")
    run("tools/covers.py")
    run("tools/next/guide.py")
    run("tools/next/check_book.py")
    run("tools/next/usb_notes.py", "--check")
    run("tools/next/check_handoff.py")
    run("tools/next/check_direct.py")
    run("tools/next/note_compose.py")
    run("tools/next/news_preview.py")
    run("tools/check_news.py")
    run("tools/check_weather.py")
    run("tools/package_pw3.py")
    run("tools/check_trial.py")
    print("Complete. See dist/ for the PW3 trial and SHA-256.")


if __name__ == "__main__":
    main()
