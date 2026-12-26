"""Check time zones and host invariants against both Linux targets using synthetic I/O."""
from contextlib import nullcontext
import os
from pathlib import Path
import subprocess
from build_screenprobe import ROOT, ZIG
from place_data import generate


def run():
    generate()
    env = os.environ.copy()
    env.setdefault("ZIG_GLOBAL_CACHE_DIR", str(ROOT / ".deps/zig-cache"))
    env.setdefault("ZIG_LOCAL_CACHE_DIR", str(ROOT / ".deps/zig-local"))
    qemu = Path(".deps/arm-test/qemu-arm")
    prefix = ["wsl.exe", "-d", "Ubuntu", "--exec"] if os.name == "nt" else []
    for arch in ("x86_64-linux-musl", "arm-linux-musleabi"):
        runner = prefix.copy()
        if arch.startswith("arm"):
            runner.extend([qemu.as_posix() if qemu.is_file() else "qemu-arm", "-cpu", "cortex-a9"])
        for name in ("clock", "screenprobe", "place"):
            exe = f"build/core-{name}-{arch}"
            extra = ["native/clock.c"] if name == "clock" else []
            subprocess.run([ZIG, "cc", "-target", arch, "-std=gnu99", "-static", "-Os", "-s",
                            "-Wall", "-Wextra", "-Werror", "-UNDEBUG", "-Ibuild/travel",
                            f"tests/test_{name}.c", *extra, "-o", exe], cwd=ROOT, env=env, check=True)
            data = ROOT / "build/travel/local-time.txt"
            with data.open("rb") if name == "place" else nullcontext() as stream:
                subprocess.run([*runner, exe], cwd=ROOT, stdin=stream, check=True, timeout=200)
            print(arch, name, "OK", flush=True)


if __name__ == "__main__":
    run()
