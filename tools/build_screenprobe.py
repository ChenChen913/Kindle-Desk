"""Build and check the read-only PW3 screen probe. Requires Zig 0.14.1."""
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess

ROOT = Path(__file__).resolve().parents[1]
LOCAL = ROOT / ".deps/zig-x86_64-windows-0.14.1/zig.exe"
ZIG = os.getenv("ZIG") or (str(LOCAL) if LOCAL.is_file() else shutil.which("zig"))


def zig_cc(target, source, dest):
    if not ZIG or subprocess.check_output([ZIG, "version"], text=True).strip() != "0.14.1":
        raise RuntimeError("Set ZIG to the Zig 0.14.1 executable")
    env = dict(os.environ)
    env.setdefault("ZIG_GLOBAL_CACHE_DIR", str(ROOT / ".deps/zig-cache"))
    env.setdefault("ZIG_LOCAL_CACHE_DIR", str(ROOT / ".deps/zig-local"))
    dest.parent.mkdir(exist_ok=True, parents=True)
    subprocess.run([ZIG, "cc", "-target", target, "-static", "-Os", "-s", "-std=c99",
                    "-Wall", "-Wextra", "-Werror", "-fno-ident", str(source),
                    "-o", str(dest)], cwd=ROOT, env=env, check=True)


def verify_arm(path):
    binary = path.read_bytes()
    if binary[:7] != b"\x7fELF\x01\x01\x01" or struct.unpack_from("<HH", binary, 16) != (2, 40):
        raise ValueError("Expected a little-endian ARM ELF32 executable")
    flags = struct.unpack_from("<I", binary, 36)[0]
    if flags >> 24 != 5 or flags & 0x600 != 0x200:
        raise ValueError("Expected ARM EABI5 soft float")
    phoff = struct.unpack_from("<I", binary, 28)[0]
    size, count = struct.unpack_from("<HH", binary, 42)
    headers = [struct.unpack_from("<8I", binary, phoff + i * size) for i in range(count)]
    if not any(h[0] == 1 for h in headers) or any(h[0] in (2, 3) for h in headers):
        raise ValueError("Expected a statically linked program")
    if any(h[6] & 3 == 3 for h in headers):
        raise ValueError("Unexpected writable executable memory")
    print(path.name, len(binary), "ARM EABI5 soft float, static", hashlib.sha256(binary).hexdigest())


if __name__ == "__main__":
    output = ROOT / "build/kindle/screenprobe"
    zig_cc("arm-linux-musleabi", ROOT / "native/screenprobe.c", output)
    verify_arm(output)
