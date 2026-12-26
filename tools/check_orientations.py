"""Compare host/ARM CLOCK_ORIENTATION_AUDIT output and the rendered PNG sets."""
import argparse
from collections import Counter
import hashlib
from pathlib import Path
import re
import sys

SCREENS = """
analog auto-city cities city-search coordinates count-up country digital durations
flap gallery goal goal-edit guide-index guide-open guide-text legacy-contents
legacy-marks legacy-reader location-phone location-qr manga matrix news-daily
news-detail news-qr news-top notes notes-add notes-month notes-phone notes-pinyin
notes-qr notes-received notes-recent notes-settings notes-usb online-results pixel
place-preview places pomodoro power pure settings stack stopwatch tech timer tools
weather weather-demo zone-search
""".split()
ANGLES = (0, 90, 270)


def draws(log):
    data = log.read_bytes()
    if b"daily=ok" not in data or b"end=0 presented=1" not in data:
        raise ValueError("Incomplete simulation")
    observed = Counter((key.decode("ascii"), int(angle)) for key, angle in
                       re.findall(rb"^screen\t([a-z-]+)\t(\d+)\r?$", data, re.M))
    expected = {(key, angle) for key in SCREENS for angle in ANGLES}
    if set(observed) != expected:
        raise ValueError(f"Check missing or new screens: {set(observed) ^ expected}")
    return observed


def images(folder):
    return {p.name: hashlib.sha256(p.read_bytes()).hexdigest()
            for p in folder.glob("daily-*.png")}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("host_log", "arm_log", "host_images", "arm_images"):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    counts = draws(args.host_log)
    if counts != draws(args.arm_log):
        raise SystemExit("Draw counts differ")
    pictures = images(args.host_images)
    if not pictures or pictures != images(args.arm_images):
        raise SystemExit("Image sets differ or are missing")
    print("screen,portrait,cw90,cw270")
    for key in sorted(SCREENS):
        print(key, *(counts[key, angle] for angle in ANGLES), sep=",")
    print(f"{len(SCREENS)} screens, {sum(counts.values())} draws, "
          f"{len(pictures)} identical PNG pairs", file=sys.stderr)
