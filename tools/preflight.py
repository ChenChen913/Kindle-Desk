"""Read-only checks for the daily-v36 PW3 Wi-Fi trial. Python 3.10+, standard library."""
import argparse
from hashlib import sha256
import os
from pathlib import Path
import shutil
import stat

TAG = "daily-v36-pw3.1"
TARGET = ("PW3-WiFi", "5.16.2.1.1", "409747 002")
# Release lock. Never regenerate this list automatically from a user's device.
HASHES = {
    "DeskClock/clock-preview": "ba00b4a067675ee774a605457e8f202dff474ab3e0dcd4af037e36e9b0e71003",
    "DeskClock/clock.png": "cf0dc69f3cc822ee1116108e09ebefb0acef34afe1b99dd1db08a00efffcefea",
    "DeskClock/help-v1.dat": "62f5a2c6c3014a20813abd5c3cf908f9a4c1825dda8e1333a2c4d2ec14931ffd",
    "DeskClock/notes.png": "ffbfbf83899d7d588b9c89a5265a31bae8d44b91ee04c0b4f31432b6e025a769",
    "DeskClock/study.png": "80453a902fdcdd89bd6b6f232444028158049f2470009973c587d0cd8a4616ba",
    "DeskClock/timer.png": "30e04981295610a704abdd9839220980d7b7500efe7cc7123025f7e5eac03050",
    "documents/DailyNotes.sh": "d4e867654edb494ae8c7365096700b2c8557c618409e8337c8ba156ccc6d6c2b",
    "documents/DeskClock.sh": "608fa2549dab8a5894623a357b081750a9ddaad98c1cd967bfdd421273106ea4",
    "documents/DeskStudy.sh": "3699f512cff9cb3d8d12829f653809d1edfe8491fe56e2321195a2444d8719b1",
    "documents/DeskTimer.sh": "5f4330203a2622eddbe9da53ba38f000d147f225332a4aaf265113ef983bc2bd",
    "documents/使用指南.mobi": "5b3c826ff7fca130c8627d9ddf0baaa4468e55f9e60387322bd74474653c1d79",
}
MARGIN = 64 * 1024 * 1024  # Conservative trial policy, including room for indexing and recovery.


def check_node(path, *, directory):
    info = path.lstat()
    check = stat.S_ISDIR if directory else stat.S_ISREG
    if not check(info.st_mode) or getattr(info, "st_file_attributes", 0) & 0x400:
        raise ValueError("Expected ordinary files and directories, without links or junctions")
    return info


def check_payload(root, *, exact=True):
    check_node(root, directory=True)
    expected = {Path(key) for key in HASHES}
    folders = {p.parent for p in expected}
    for d in folders:
        check_node(root / d, directory=True)
    if exact:
        if {p.name for p in root.iterdir()} != {d.name for d in folders}:
            raise ValueError("Unexpected top-level entries under Kindle/")
        if {p.relative_to(root) for d in folders for p in (root / d).iterdir()} != expected:
            raise ValueError("Package file list differs from the 11 approved paths")
    size = 0
    for key, digest in HASHES.items():
        p = root / key
        n = check_node(p, directory=False).st_size
        if n > 16 * 1024 * 1024 or sha256(p.read_bytes()).hexdigest() != digest:
            raise ValueError(f"Hash mismatch for {key}")
        size += n
    return size


def check_target(root, target, size, *, after=False):
    if tuple(target) != TARGET:
        raise ValueError("Only PW3-WiFi, firmware 5.16.2.1.1, build 409747 002 is eligible")
    check_node(root, directory=True)
    docs = root / "documents"
    check_node(docs, directory=True)
    if after:
        check_payload(root, exact=False)
        return
    # Query only package paths. Do not list books, serial numbers or user data.
    conflicts = [root / "DeskClock", docs / "使用指南.sdr", docs / "使用指南.mbp"]
    conflicts.extend(root / p for p in HASHES if p.startswith("documents/"))
    for p in conflicts:
        try:
            p.lstat()
        except FileNotFoundError:
            continue
        raise ValueError(f"Existing {p.name}. Stop, preserve the original and do not overwrite")
    if not all(os.access(p, os.W_OK) for p in (root, docs)):
        raise ValueError("Destination appears read-only")
    if shutil.disk_usage(root).free < size + MARGIN:
        raise ValueError("Insufficient free space for the files plus a 64 MiB reserve")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--payload", type=Path, help="Extracted Kindle/ directory")
    parser.add_argument("--root", type=Path, help="Optional explicitly chosen USB root")
    parser.add_argument("--model")
    parser.add_argument("--firmware")
    parser.add_argument("--build")
    parser.add_argument("--after", action="store_true", help="Read back the 11 files after manual copying")
    args = parser.parse_args()
    if args.after and not args.root:
        parser.error("--after requires --root")
    if not args.payload:
        args.payload = Path(__file__).absolute().parent / "Kindle"
    if not args.root and any((args.model, args.firmware, args.build)):
        parser.error("Pass --root to check a manually identified device")
    try:
        size = check_payload(args.payload)
        print(f"{TAG}: verified {len(HASHES)} packaged files, {size} bytes")
        if args.root:
            check_target(args.root, (args.model, args.firmware, args.build), size, after=args.after)
            print("Readback passed" if args.after else "No known collisions and enough reported space")
            print("Model and firmware are self-reported. No write test or launcher detection performed.")
    except (ValueError, OSError) as error:
        parser.exit(1, f"STOP: {error}\n")


if __name__ == "__main__":
    main()
