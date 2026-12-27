"""Run both off-screen PW3 models, compare all PNGs and keep the host guide inputs."""
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from check_orientations import draws, images

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"
FLAGS = ["CLOCK_" + k + "=1" for k in ("AUDIT", "FACES", "STUDY", "TRAVEL", "ORIENTATION_AUDIT")]


def run(arch, base):
    folder = base / arch
    target = folder / "build"
    target.mkdir(parents=True)
    shutil.copyfile(BUILD / "next/help-v1.dat", target / "test-help-v1.dat")
    shutil.copyfile(BUILD / "fixtures/study-v1.dat", target / "test-study-v1.dat")
    test = BUILD / ("test_daily_arm" if arch == "arm" else "test_daily")
    cmd = ["env", *FLAGS]
    if arch == "arm":
        local = ROOT / ".deps/arm-test/qemu-arm"
        qemu = Path(os.path.relpath(local, folder)).as_posix() if local.is_file() else "qemu-arm"
        cmd += [qemu, "-cpu", "cortex-a9"]
    cmd.append(Path(os.path.relpath(test, folder)).as_posix())
    if os.name == "nt":
        cmd = ["wsl.exe", "-d", "Ubuntu", "--exec", *cmd]
    log = BUILD / (arch + "-audit.txt")
    with log.open("wb") as out:
        subprocess.run(cmd, cwd=folder, stdout=out, timeout=780, check=True)
    return draws(log), images(target)


def simulate():
    with tempfile.TemporaryDirectory(prefix="audit-", dir=BUILD) as tmp:
        root = Path(tmp)
        with ThreadPoolExecutor(2) as workers:
            host, arm = workers.map(lambda arch: run(arch, root), ["host", "arm"])
        if host != arm or len(host[1]) != 356:
            raise ValueError("Unexpected number or differences in simulations")
        calendar = (root / "host/build/calendar.tsv").read_bytes()
        if calendar != (root / "arm/build/calendar.tsv").read_bytes() or len(calendar.splitlines()) != 10592:
            raise ValueError("Calendar regression")
        if hashlib.sha256(calendar).hexdigest() != "e5146a9caa48322a942bb76ccab555192feb6ee44f8b735344060fb3c5dd15b5":
            raise ValueError("Calendar differs from the audited v36 table")
        (BUILD / "calendar.tsv").write_bytes(calendar)
        for name in host[1]:
            shutil.copyfile(root / "host/build" / name, BUILD / name)
        if os.environ.get("CLOCK_KEEP_PROOFS") == "1":
            for arch in ("host", "arm"):
                proof = BUILD / ("proof-" + arch)
                proof.mkdir(exist_ok=True)
                for name in host[1]:
                    shutil.copyfile(root / arch / "build" / name, proof / name)
        print(f"{len(host[0])} screen/orientation pairs, {sum(host[0].values())} draws per target")
        print(f"{len(host[1])} equal PNG pairs, 10592 calendar rows")
        pictures = ROOT / "images/daily-v37"
        records = json.loads((pictures / "manifest.json").read_text("utf8"))["images"]
        if len(records) != 12 or {Path(i["path"]).name for i in records} != {p.name for p in pictures.glob("*.png")}:
            raise ValueError("Missing or unlisted public figures")
        for record in records:
            entry = pictures / Path(record["path"]).name
            if hashlib.sha256(entry.read_bytes()).hexdigest() != host[1][record["render"]]:
                raise ValueError("Review public figure " + entry.name)
        print("Verified all twelve figures and the audited calendar")


if __name__ == "__main__":
    simulate()
