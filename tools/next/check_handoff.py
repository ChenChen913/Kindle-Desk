"""Run the native guide handoff against a mock launcher in WSL or Linux."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from build_screenprobe import ROOT, zig_cc

with tempfile.TemporaryDirectory(dir=ROOT/".deps") as tmp:
    folder = Path(tmp)
    zig_cc("x86_64-linux-musl", ROOT/"tests/guide_handoff.c", folder/"simulate")
    for scenario, marker in (("open", "sample=3 foreground=reader"),
                             ("pw3", "guide=requested after=launcher-left"),
                             ("view", "source=view foreground=home"),
                             ("missing", "guide=requested after=awake-fallback"),
                             ("sleep", "guide=cancelled reason=inactive"),
                             ("switch", "cancelled foreground=other"),
                             ("reject", "guide=rejected"), ("timeout", "guide=rejected")):
        case = folder/scenario
        case.mkdir()
        cmd = ["env", "SCENARIO="+scenario, "../simulate"]
        cwd = case
        if os.name == "nt":
            # wsl.exe can retain a handle to its Windows cwd after the Linux
            # command has returned. Keep that handle outside the test tree.
            cwd = ROOT
            cmd = ["wsl.exe", "-d", "Ubuntu", "--exec", "sh", "-c",
                   'cd "$1" && shift && exec "$@"', "test", case.relative_to(ROOT).as_posix(), *cmd]
        run = subprocess.run(cmd, cwd=cwd, capture_output=True, timeout=26)
        log = run.stdout.decode()
        print(scenario, log, flush=True)
        assert run.returncode == 0 and "guide=queued" in log and marker in log, run.stderr
        assert log.count("guide=requested") == int(scenario in ("open","missing","view","pw3"))
        if scenario=="pw3":
            assert log.index("foreground=launcher") < log.index("foreground=unknown") < log.index(marker)
        if "guide=requested" in log:
            assert "sample=3 foreground=reader" in log
print("Guide handoff OK: launcher exit, home, view-only, missing properties, sleep, one exact URI, app switch, refusal, timeout")
