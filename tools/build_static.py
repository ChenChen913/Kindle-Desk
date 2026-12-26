"""Build the fully static X11 clock using pinned, local copies of upstream sources."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tarfile
import urllib.request
from build_screenprobe import ROOT, ZIG, verify_arm

BASE = ROOT / ".deps/preview2"
BUILD = ROOT / "build"
DEB = "https://deb.debian.org/debian/pool/main/"
SOURCES = {
    "libxcb": ("libxcb/libxcb-1.17.0", DEB + "libx/libxcb/libxcb_1.17.0.orig.tar.gz",
               "2c69287424c9e2128cb47ffe92171e10417041ec2963bceafb65cb3fcf8f0b85"),
    "proto": ("xcb-proto/xcb-proto-1.17.0", DEB + "x/xcb-proto/xcb-proto_1.17.0.orig.tar.gz",
              "392d3c9690f8c8202a68fdb89c16fd55159ab8d65000a6da213f4a1576e97a16"),
    "xau": ("libxau/libXau-1.0.11", DEB + "libx/libxau/libxau_1.0.11.orig.tar.gz",
            "3a321aaceb803577a4776a5efe78836eb095a9e44bbc7a465d29463e1a14f189"),
    "x11": ("xorgproto/xorgproto-2024.1", DEB + "x/xorgproto/xorgproto_2024.1.orig.tar.gz",
            "4f6b9b4faf91e5df8265b71843a91fc73dc895be6210c84117a996545df296ce"),
    "vg": ("plutovg-1.3.3", "https://codeload.github.com/sammycage/plutovg/tar.gz/refs/tags/v1.3.3",
           "2b0d17a6e016f47b86f9c00e2cb82600041b1ea1f7d2a00c2d46ae542cbfed3c"),
}


def prepare():
    BASE.mkdir(parents=True, exist_ok=True)
    paths = {}
    for name, (folder, url, digest) in SOURCES.items():
        archive = BASE / ("plutovg-1.3.3.tar.gz" if name == "vg" else url.split("/")[-1])
        if not archive.exists():
            with urllib.request.urlopen(url, timeout=45) as response:
                content = response.read()
            if hashlib.sha256(content).hexdigest() != digest:
                raise ValueError("Download failed verification: " + name)
            archive.write_bytes(content)
        if hashlib.sha256(archive.read_bytes()).hexdigest() != digest:
            raise ValueError("Source archive changed: " + name)
        paths[name] = BASE / folder
        if not paths[name].is_dir():
            with tarfile.open(archive) as src:
                src.extractall(paths[name].parent, filter="data")
    gen = BASE / "gen"
    (gen / "man").mkdir(exist_ok=True, parents=True)
    src = paths["libxcb"] / "src"
    proto = paths["proto"]
    for n in ("xproto", "bigreq", "xc_misc"):
        if not (gen / (n+".c")).exists() or not (gen / (n+".h")).exists():
            subprocess.run([sys.executable, "-B", "-X", "utf8", str(src / "c_client.py"),
                            "-c", "libxcb", "-l", "X11", "-s", "3", "-p", str(proto),
                            (proto / "src" / (n+".xml")).as_posix()], cwd=gen, check=True)
    (gen / "config.h").write_text(
        "#define HAVE_ABSTRACT_SOCKETS 1\n#define HAVE_GETADDRINFO 1\n#define HAVE_SENDMSG 1\n"
        "#define HAVE_UNISTD_H 1\n#define USE_POLL 1\n#define XCB_QUEUE_BUFFER_SIZE 16384\n"
        "#define PACKAGE_VERSION_MAJOR 1\n#define PACKAGE_VERSION_MINOR 17\n"
        "#define PACKAGE_VERSION_PATCHLEVEL 0\n", encoding="ascii")
    inc = [src, gen, paths["xau"]/"include", paths["x11"]/"include", paths["vg"]/"include", BUILD]
    cfiles = [src / ("xcb_"+n+".c") for n in ("conn","out","in","ext","xid","list","util","auth")]
    cfiles += [gen / (n+".c") for n in ("xproto", "bigreq", "xc_misc")]
    cfiles += [paths["xau"] / ("Au"+n+".c") for n in ("Dispose","FileName","GetBest","Read")]
    cfiles += sorted((paths["vg"] / "source").glob("plutovg-*.c"))
    notices = [paths[k] / "COPYING" for k in ("libxcb","proto","xau")]
    notices += [paths["x11"]/"COPYING-x11proto", paths["vg"]/"LICENSE", paths["vg"]/"source/FTL.TXT"]
    (BUILD / "preview2-notices.txt").write_bytes(b"\n\n".join(
        str(f.relative_to(BASE)).encode()+b"\n"+f.read_bytes() for f in notices))
    return inc, cfiles


def build(args):
    if not ZIG or subprocess.check_output([ZIG,"version"],text=True).strip() != "0.14.1":
        raise RuntimeError("Use Zig 0.14.1")
    from daily_data import make_daily
    make_daily(ROOT / "assets", BUILD)
    inc, cfiles = prepare()
    if args.daily:
        from next.share_build import prepare_share
        qr = prepare_share(ROOT, BUILD)
        inc.append(qr.parent)
        cfiles.append(qr)
        from next.news_build import prepare_news
        compression, decoder = prepare_news(ROOT, BUILD)
        inc.append(compression)
        cfiles.extend(decoder)
    env = dict(os.environ)
    env.setdefault("ZIG_GLOBAL_CACHE_DIR", str(BASE.parent / "zig-cache"))
    env.setdefault("ZIG_LOCAL_CACHE_DIR", str(BASE.parent / "zig-local"))
    target = "x86_64-linux-musl" if args.host else "arm-linux-musleabi"
    out = BUILD / ("test_static" if args.host else
                   "test_static_arm" if args.test_arm else "kindle/clock-static")
    if args.daily:
        out = out.with_name(out.name.replace("static", "daily"))
    out.parent.mkdir(exist_ok=True, parents=True)
    flags = [ZIG, "cc", "-target", target, "-std=gnu99", "-static", "-Os", "-s",
             "-D_GNU_SOURCE", "-DHAVE_CONFIG_H", "-DPLUTOVG_BUILD_STATIC",
             "-ffunction-sections", "-fdata-sections", "-Wl,--gc-sections",
             "-fno-ident", "-fno-strict-aliasing"] + ["-I"+str(d) for d in inc]
    if args.host or args.test_arm:
        flags.append("-DCLOCK_HOST_TEST")
    if args.daily:
        flags.append("-DCLOCK_DAILY")
    objects = []
    if args.daily:
        from weather_build import weather_lib
        includes, weather = weather_lib(target, env)
        flags.extend("-I"+str(d) for d in includes)
    for name in ["native/static_window.c","native/clock.c"] + (["native/weather.c"] if args.daily else []):
        obj = str(BASE / (Path(name).stem + "-" + out.name + ".o"))
        objects.append(obj)
        cc = [opt for opt in flags if opt not in ("-Wl,--gc-sections","-s","-static")]
        subprocess.run(cc+["-Wall","-Wextra","-Werror","-Wno-unused-command-line-argument",
                              "-c",str(ROOT/name),"-o",obj], cwd=ROOT, env=env, check=True)
    subprocess.run(flags + objects + [str(c) for c in cfiles] + ([weather] if args.daily else [])
                   + ["-lm", "-o", str(out)], cwd=ROOT, env=env, check=True)
    if not args.host:
        verify_arm(out)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    tests = parser.add_mutually_exclusive_group()
    tests.add_argument("--host", action="store_true")
    tests.add_argument("--test-arm", action="store_true")
    parser.set_defaults(daily=True)
    build(parser.parse_args())
