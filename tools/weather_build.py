"""Pinned, static weather dependencies. Never read the workstation's private CA store."""
import hashlib
import base64
import re
import os
from pathlib import Path
import subprocess
import tarfile
import urllib.request
from build_screenprobe import ROOT, ZIG

BASE = ROOT / ".deps/weather"
BUILD = ROOT / "build"
SOURCES = {
    "mbedtls-3.6.8.tar.bz2": (
        "https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.8/mbedtls-3.6.8.tar.bz2",
        "bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b"),
    "yyjson-0.13.0.tar.gz": (
        "https://codeload.github.com/ibireme/yyjson/tar.gz/refs/tags/0.13.0",
        "34e0f62a2bc11ab20d601e8ca1cc2b2079503aa45119a19133d89d19b94a0fae"),
    "cacert.pem": ("https://curl.se/ca/cacert-2026-12-03.pem",
                   "e356a5219f234da64b8589947e3a6f1ed9fc0906358c8d354d804bf3c0ff2f12"),
}


def prepare_roots(pem):
    """Keep the pinned trust set intact and move PEM decoding off the PW3."""
    blocks = re.findall(r"-----BEGIN CERTIFICATE-----\s*(.*?)\s*-----END CERTIFICATE-----",
                        pem, re.DOTALL)
    if len(blocks) != 113 or len(blocks) != pem.count("BEGIN CERTIFICATE"):
        raise ValueError("Unexpected root count in the pinned 2026-12-03 bundle")
    lines = ["/* Private build output from the verified Mozilla CA bundle. */"]
    for i, block in enumerate(blocks):
        der = base64.b64decode("".join(block.split()), validate=True)
        lines.append(f"static const unsigned char root_{i}[]={{")
        for j in range(0, len(der), 32):
            lines.append(",".join(str(b) for b in der[j:j+32]) + ",")
        lines.append("};")
    lines.append("static const struct { const unsigned char *der; size_t size; } weather_roots[]={")
    lines.extend(f"{{root_{i},sizeof root_{i}}}," for i in range(len(blocks)))
    lines.append("};")
    (BUILD / "weather_roots.h").write_text("\n".join(lines)+"\n", encoding="ascii")


def weather_lib(target, env, *, legacy_test=False):
    BASE.mkdir(exist_ok=True, parents=True)
    for name, (url, digest) in SOURCES.items():
        path = BASE / name
        if not path.exists():
            with urllib.request.urlopen(url, timeout=60) as src:
                data = src.read()
            if hashlib.sha256(data).hexdigest() != digest:
                raise ValueError("Download failed verification: " + name)
            path.write_bytes(data)
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError("Weather dependency changed: " + name)
        if ".tar." in name and not (BASE / name.split(".tar.")[0]).is_dir():
            with tarfile.open(path) as src:
                src.extractall(BASE, filter="data")

    tls, yy = BASE / "mbedtls-3.6.8", BASE / "yyjson-0.13.0"
    prepare_roots((BASE / "cacert.pem").read_text(encoding="utf-8"))
    notices = [tls / "LICENSE", yy / "LICENSE", BASE / "cacert.pem"]
    attribution = (ROOT / "docs/weather-data.txt").read_bytes()
    (BUILD / "weather-notices.txt").write_bytes(attribution + b"\n\n" + b"\n\n".join(
        str(f.relative_to(BASE)).encode() + b"\n" + f.read_bytes() for f in notices))
    inc = [tls / "include", yy / "src"]
    extra = tls / "3rdparty"
    ev, p = extra / "everest", extra / "p256-m"
    internal = [tls / "library", ev / "include", ev / "include/everest",
                ev / "include/everest/kremlib", p / "p256-m/include",
                p / "p256-m/include/p256-m", p / "p256-m_driver_interface"]
    files = sorted((tls / "library").glob("*.c")) + [yy / "src/yyjson.c",
             p / "p256-m/p256-m.c", p / "p256-m_driver_entrypoints.c",
             ev / "library/everest.c", ev / "library/x25519.c", ev / "library/Hacl_Curve25519_joined.c"]
    if legacy_test:
        # tests/legacy_linux.c includes this exact module with ENOSYS emulation.
        files.remove(tls / "library/entropy_poll.c")
    lib = BASE / ("weather-" + target + ("-legacy-test" if legacy_test else "") + ".a")
    args = [ZIG, "build-lib", "-target", target, "-O", "ReleaseSmall", "-lc",
            "-femit-bin=" + str(lib)] + ["-I" + str(d) for d in inc + internal]
    subprocess.run(args + ["-cflags", "-std=gnu99", "-ffunction-sections", "-fdata-sections",
                           "--"] + [str(f.relative_to(BASE)) for f in files], cwd=BASE,
                   env=env, check=True)
    return inc, str(lib)


if __name__ == "__main__":
    for target in ("x86_64-linux-musl", "arm-linux-musleabi"):
        print(weather_lib(target, dict(os.environ, ZIG_GLOBAL_CACHE_DIR=str(BASE.parent / "zig-cache"),
                                      ZIG_LOCAL_CACHE_DIR=str(BASE.parent / "zig-local"))))
