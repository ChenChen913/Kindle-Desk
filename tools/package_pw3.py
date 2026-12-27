"""Build and read back only the audited daily-v37 PW3 trial files. No device operations."""
from hashlib import sha256
from pathlib import Path
import tempfile
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from build_screenprobe import ROOT, verify_arm
from preflight import HASHES, TAG, check_payload

BUILD = ROOT / "build"
DIST = ROOT / "dist"
BASENAME = "Kindle-Desk-" + TAG
ZIP = DIST / (BASENAME + ".zip")
DOCS = {
    "START-HERE.md": "docs/install.md",
    "preflight.py": "tools/preflight.py",
    "LICENSE": "LICENSE",
    "THIRD_PARTY.md": "THIRD_PARTY.md",
    "PC/usb-notes.html": "build/next/usb-notes.html",
    "PC/guide.html": "build/next/guide.html",
    "assets/OFL.txt": "assets/OFL.txt",
}
for name in ("musl", "zig", "stb", "tzdata", "Apache-2.0", "MPL-2.0", "pypinyin", "pinyin-data", "phrase-pinyin-data"):
    DOCS[f"licenses/{name}.txt"] = f"licenses/{name}.txt"
for name in ("preview2-notices", "weather-notices", "qr-license", "zlib-license"):
    DOCS[f"licenses/{name}.txt"] = f"build/{name}.txt"


def inputs():
    app = BUILD / "kindle/clock-daily"
    verify_arm(app)
    data = {}
    for path, digest in HASHES.items():
        name = Path(path).name
        if name == "clock-preview":
            src = app
        elif name.endswith(".sh"):
            src = ROOT / "device" / name
        else:
            src = BUILD / "next" / name.replace("使用指南", "guide")
        content = src.read_bytes()
        if sha256(content).hexdigest() != digest:
            raise ValueError("Release lock mismatch for " + path)
        data["Kindle/" + path] = content
    for path, src in DOCS.items():
        data[path] = (ROOT / src).read_bytes()
        if not data[path]:
            raise ValueError("Empty file " + path)
    data["SHA256SUMS.txt"] = "".join(
        f"{sha256(data[name]).hexdigest()}  {name}\n" for name in sorted(data)
    ).encode("utf-8")
    return data


def create():
    data = inputs()
    DIST.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=DIST) as folder:
        tmp = Path(folder) / ZIP.name
        with ZipFile(tmp, "w") as archive:
            for name in sorted(data):
                item = ZipInfo(name, (2026, 12, 26, 0, 0, 0))
                item.create_system = 3
                executable = name.endswith((".sh", "/clock-preview"))
                item.external_attr = (0o100755 if executable else 0o100644) << 16
                archive.writestr(item, data[name], compress_type=ZIP_DEFLATED, compresslevel=9)
        with ZipFile(tmp) as archive:
            if archive.namelist() != sorted(data) or archive.testzip() is not None:
                raise ValueError("Invalid archive listing or CRC")
            for name, expected in data.items():
                if archive.read(name) != expected:
                    raise ValueError("Readback failed for " + name)
                if name.startswith("Kindle/"):
                    p = Path(folder) / name
                    p.parent.mkdir(parents=True, exist_ok=True)
                    p.write_bytes(archive.read(name))
        installed = check_payload(Path(folder) / "Kindle")
        tmp.replace(ZIP)
    digest = sha256(ZIP.read_bytes()).hexdigest()
    ZIP.with_suffix(".zip.sha256").write_bytes(f"{digest}  {ZIP.name}\n".encode("ascii"))
    print(f"{ZIP.name}: {len(data)} files, {ZIP.stat().st_size} bytes, {installed} on device")
    print("SHA256", digest)


if __name__ == "__main__":
    create()
