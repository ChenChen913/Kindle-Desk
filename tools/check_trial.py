"""Exercise the actual ZIP entirely in a new temporary directory under build/."""
from hashlib import sha256
from pathlib import Path
import shutil
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch
from zipfile import ZipFile

from package_pw3 import ZIP, DOCS, BUILD
from preflight import HASHES, TARGET, check_payload, check_target


def refuse(action, *args, **kwargs):
    try:
        action(*args, **kwargs)
    except (OSError, ValueError):
        return
    raise AssertionError("Check should have stopped")


def snapshot(folder):
    return {p.relative_to(folder): p.read_bytes() for p in folder.rglob("*") if p.is_file()}


def test(base):
    source = base / "Kindle"
    root = base / "mock"
    docs = root / "documents"
    docs.mkdir(parents=True)
    (docs / "sample.mobi").write_bytes(b"book")
    (docs / "sample.sdr").mkdir()
    (docs / "sample.sdr/progress").write_bytes(b"stay on page 12")
    before = snapshot(root)
    expected = sorted([*DOCS, "SHA256SUMS.txt", *("Kindle/" + k for k in HASHES)])
    with ZipFile(ZIP) as archive:
        assert archive.namelist() == expected and archive.testzip() is None
        checks = archive.read("SHA256SUMS.txt").decode().splitlines()
        assert len(checks) == len(expected) - 1
        assert checks == [sha256(archive.read(p)).hexdigest() + "  " + p
                          for p in expected if p != "SHA256SUMS.txt"]
        for k in HASHES:
            name = "Kindle/" + k
            file = source / k
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_bytes(archive.read(name))
            if name.endswith((".sh", "clock-preview")):
                assert archive.getinfo(name).external_attr >> 16 & 0o111 == 0o111
    size = check_payload(source)
    check_target(root, TARGET, size)
    for i in range(3):
        wrong = list(TARGET)
        wrong[i] = "unknown"
        refuse(check_target, root, wrong, size)
    with patch("preflight.shutil.disk_usage", return_value=SimpleNamespace(free=size)):
        refuse(check_target, root, TARGET, size)
    with patch("preflight.os.access", return_value=False):
        refuse(check_target, root, TARGET, size)
    for p in (docs / "DeskClock.sh", docs / "使用指南.mobi", docs / "使用指南.sdr"):
        p.write_bytes(b"earlier work")
        refuse(check_target, root, TARGET, size)
        assert p.read_bytes() == b"earlier work"
        p.unlink()
    # Only generated mock objects are moved. Never perform installation on a user path.
    for count in (3, len(HASHES), len(HASHES)):
        check_target(root, TARGET, size)
        selected = list(HASHES)[:count]
        for key in selected:
            p = root / key
            p.parent.mkdir(parents=True, exist_ok=True)
            with p.open("xb") as f:
                f.write((source / key).read_bytes())
        refuse(check_target, root, TARGET, size)
        if count < len(HASHES):
            refuse(check_target, root, TARGET, size, after=True)
        else:
            check_target(root, TARGET, size, after=True)
            note = root / "DeskClock/notes-20000101.cfg"
            note.write_bytes(b"synthetic draft")
            check_target(root, TARGET, size, after=True)
            backed_up = snapshot(root)
            assert backed_up[note.relative_to(root)] == b"synthetic draft"
            for p in before:
                assert backed_up[p] == before[p]
        with TemporaryDirectory(dir=base) as stash:
            shutil.move(root / "DeskClock", Path(stash) / "DeskClock")
            for key in selected:
                if key.startswith("documents/"):
                    shutil.move(root / key, Path(stash) / Path(key).name)
            assert snapshot(root) == before
            if count == len(HASHES):
                assert (Path(stash) / note.relative_to(root)).read_bytes() == b"synthetic draft"
    (source / "DeskClock/unlisted.cfg").write_bytes(b"private")
    refuse(check_payload, source)
    (source / "DeskClock/unlisted.cfg").unlink()
    (source / "DeskClock/clock-preview").write_bytes(b"truncated")
    refuse(check_payload, source)
    print("PW3 trial OK: ZIP, checksums, model, firmware, build, space, conflicts, read-only,")
    print("interruption, readback, preserved book and notes, rollback, reinstall, extra files, corruption")


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Run without -O")
    with TemporaryDirectory(dir=BUILD) as folder:
        test(Path(folder))
