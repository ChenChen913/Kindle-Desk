"""Test Linux and ARM via WSL loopback. --live relays opaque TLS records through
Windows to the one production server. Neither end changes the trust store."""
import argparse
import os
from pathlib import Path
import socket
import subprocess
import sys
import threading
import ipaddress
import time


def copy_bytes(source, dest):
    try:
        while data := os.read(source.fileno(), 8192):
            dest.sendall(data)
        dest.shutdown(socket.SHUT_WR)
    except OSError:
        pass


def linux_test(binary, mode):
    import ssl
    command = ([(".deps/arm-test/qemu-arm" if Path(".deps/arm-test/qemu-arm").exists() else "qemu-arm"), "-cpu", "cortex-a9"]
               if binary.endswith("_arm") else []) + [binary]
    if mode == "offline":
        return subprocess.call(command)
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.settimeout(15)
        listener.listen(1)
        child = subprocess.Popen(command + [mode, str(listener.getsockname()[1])],
                                 stdin=subprocess.DEVNULL, stdout=sys.stderr)
        conn, _ = listener.accept()
        with conn:
            conn.settimeout(16)
            if mode == "stall":
                # Hold a TCP connection open without completing a handshake.
                while conn.recv(8192):
                    pass
            elif mode == "invalid":
                context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
                context.load_cert_chain("build/local.crt", "build/local.key")
                try:
                    context.wrap_socket(conn, server_side=True)
                    raise AssertionError("untrusted server accepted")
                except ssl.SSLError:
                    pass
            else:
                threading.Thread(target=copy_bytes, args=(sys.stdin, conn), daemon=True).start()
                while data := conn.recv(8192):
                    sys.stdout.buffer.write(data)
                    sys.stdout.buffer.flush()
        return child.wait(timeout=17)


def windows_test(live, save_route):
    from build_screenprobe import ROOT, ZIG, verify_arm
    from weather_build import BASE, weather_lib
    from daily_data import make_daily
    make_daily(ROOT / "assets", ROOT / "build")
    env = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=str(BASE.parent / "zig-cache"),
               ZIG_LOCAL_CACHE_DIR=str(BASE.parent / "zig-local"))
    wsl = ["wsl.exe", "-d", "Ubuntu", "--exec"]
    subprocess.run(wsl + ["openssl", "req", "-x509", "-newkey", "ec",
                          "-pkeyopt", "ec_paramgen_curve:prime256v1", "-nodes", "-days", "1",
                          "-keyout", "build/local.key", "-out", "build/local.crt",
                          "-subj", "/CN=localhost"], check=True)
    for arm, legacy in ((False, False), (False, True), (True, False), (True, True)):
        target = "arm-linux-musleabi" if arm else "x86_64-linux-musl"
        name = "build/test_weather" + ("_legacy" if legacy else "") + ("_arm" if arm else "")
        inc, lib = weather_lib(target, env, legacy_test=legacy)
        extra = (["-DWEATHER_LEGACY_TEST", "-I"+str(BASE / "mbedtls-3.6.8/library"),
                  "tests/legacy_linux.c"] if legacy else [])
        subprocess.run([ZIG, "cc", "-target", target, "-std=gnu99", "-static", "-Os", "-s",
                        "-Wall", "-Wextra", "-Werror", "-UNDEBUG", "-Ibuild"] +
                       ["-I"+str(d) for d in inc] + ["tests/test_weather.c", "native/clock.c",
                       *extra, lib, "-o", name], env=env, check=True)
        if arm:
            verify_arm(Path(name))
        runner = wsl + ["python3", "tools/check_weather.py", name]
        for mode in ("offline", "invalid", "stall"):
            subprocess.run(runner + [mode], check=True, timeout=40)
        if live:
            with socket.create_connection(("api.open-meteo.com", 443), timeout=18) as conn:
                mode = "recover" if arm and not legacy else "live"
                peer = ipaddress.ip_address(conn.getpeername()[0])
                with subprocess.Popen(runner + [mode], stdin=subprocess.PIPE,
                                      stdout=subprocess.PIPE) as proc:
                    threading.Thread(target=copy_bytes, args=(proc.stdout, conn), daemon=True).start()
                    try:
                        while data := conn.recv(8192):
                            proc.stdin.write(data)
                            proc.stdin.flush()
                    except ConnectionError:
                        pass
                    proc.stdin.close()
                    if proc.wait(timeout=25):
                        raise RuntimeError("live HTTPS test failed")
                if mode == "recover" and save_route:
                    if peer.version != 4 or not peer.is_global or peer.is_multicast:
                        raise ValueError("Expected a public IPv4 address for this device")
                    # A single non-secret, recently tested connection hint. No
                    # temperature, user data or host override is transferred.
                    (ROOT / "build/weather_route.txt").write_text(
                        f"{peer} {int(time.time())}\n", encoding="ascii")
        print(name, "including live request" if live else "offline", "OK", flush=True)


if __name__ == "__main__":
    if sys.platform == "win32":
        parser = argparse.ArgumentParser()
        parser.add_argument("--live", action="store_true")
        parser.add_argument("--save-route", action="store_true")
        args = parser.parse_args()
        if args.save_route and not args.live:
            parser.error("--save-route requires a successful --live test")
        windows_test(args.live, args.save_route)
    else:
        sys.exit(linux_test(*sys.argv[1:]))
