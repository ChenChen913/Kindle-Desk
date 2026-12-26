"""Build a local, single-file interactive prototype. Never talks to a device."""
from pathlib import Path
import base64
import hashlib
import os
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from build_screenprobe import ZIG

HERE = Path(__file__).parent
QR = ROOT / ".deps/qr"
OUT = ROOT / "build/next/ai-news.html"


def build():
    # The native application's pinned MIT library, including the original notice.
    for name, digest in (
        ("qrcodegen.c", "300eff07ee25baaa7578f20284411638154716379437391e7e689c0e6ce81403"),
        ("qrcodegen.h", "e82df4bff37d18b5863b9e7486fe6bda1b6cda8c3b9ecebfec473907265cb589"),
    ):
        if hashlib.sha256((QR/name).read_bytes()).hexdigest() != digest:
            raise ValueError(name)
    notice = (QR/"qrcodegen.c").read_text(encoding="utf8").split("*/",1)[0][2:]
    wasm = ROOT / ".deps/news-qr.wasm"
    env = os.environ.copy()
    env.setdefault("ZIG_GLOBAL_CACHE_DIR", str(QR.parent / "zig-cache"))
    env.setdefault("ZIG_LOCAL_CACHE_DIR", str(QR.parent / "zig-local"))
    subprocess.run([ZIG, "cc", "-target", "wasm32-wasi", "-mexec-model=reactor", "-Oz", "-s", "-DNDEBUG",
                    "-Wl,--no-entry", "-Wl,--export=input", "-Wl,--export=encode", "-Wl,--export=pixel",
                    "-I"+str(QR), str(QR/"qrcodegen.c"), str(HERE/"news_qr.c"), "-o", str(wasm)],
                   cwd=ROOT, env=env, check=True)
    page = (HERE/"news_preview.html").read_text(encoding="utf8")
    if page.count("QR_WASM")!=1 or page.count("QR_NOTICE")!=1:
        raise ValueError("Missing QR placeholders")
    page = page.replace("QR_WASM",base64.b64encode(wasm.read_bytes()).decode()).replace("QR_NOTICE",notice)
    OUT.parent.mkdir(exist_ok=True,parents=True)
    OUT.write_bytes(page.encode("utf8"))
    print(OUT.name, OUT.stat().st_size, "bytes")


if __name__ == "__main__":
    build()
