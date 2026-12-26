"""Exercise the production parser, then optionally tunnel real TLS via the Windows host."""
import os
import re
import socket
import subprocess
import sys
import threading
from pathlib import Path
from build_screenprobe import ROOT, ZIG, verify_arm
from weather_build import BASE, weather_lib
from check_weather import copy_bytes
from next.news_build import prepare_news


def run(live=False):
    env = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=str(BASE.parent / "zig-cache"),
               ZIG_LOCAL_CACHE_DIR=str(BASE.parent / "zig-local"))
    wsl = ["wsl.exe", "-d", "Ubuntu", "--exec"]
    headers, sources = prepare_news(ROOT, ROOT/"build")
    for arm in (False, True):
        target = "arm-linux-musleabi" if arm else "x86_64-linux-musl"
        name = "build/test_news" + ("_arm" if arm else "")
        inc, lib = weather_lib(target, env)
        subprocess.run([ZIG, "cc", "-target", target, "-std=gnu99", "-static", "-Os", "-s",
                        "-Wall", "-Wextra", "-Werror", "-UNDEBUG", "-Ibuild", "-DCLOCK_DAILY",
                        "-Wno-deprecated-non-prototype", "-Wno-unused-parameter"] +
                       ["-I"+str(d) for d in [*inc, headers]] + ["tests/test_news.c", "native/clock.c",
                       *sources, lib, "-o", name], env=env, check=True)
        if arm:
            verify_arm(Path(name))
        runner = wsl + ["python3", "tools/check_weather.py", name]
        subprocess.run(runner + ["offline"], check=True, timeout=40)
    if not live:
        return
    story = ""
    for kind in ("0", "2", "1"):
        runner = wsl + ["env", "TEST_NEWS_ID="+story, "python3", "tools/check_weather.py", name, kind]
        with socket.create_connection(("aihot.news", 443), timeout=20) as conn:
            with subprocess.Popen(runner, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE) as proc:
                threading.Thread(target=copy_bytes, args=(proc.stdout, conn), daemon=True).start()
                try:
                    while data := conn.recv(8192):
                        proc.stdin.write(data)
                        proc.stdin.flush()
                except ConnectionError:
                    pass
                proc.stdin.close()
                code = proc.wait(timeout=25)
                logs = proc.stderr.read().decode("utf8", "replace")
                print(re.sub("test-story=.*", "", logs), flush=True)
                if code:
                    raise RuntimeError("AIHOT TLS check failed for endpoint "+kind)
                if kind=="0":
                    story = re.search(r"test-story=([a-f0-9-]{36})", logs)[1]


if __name__=="__main__":
    run("--live" in sys.argv)
