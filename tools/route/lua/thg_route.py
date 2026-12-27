#!/usr/bin/env python3
"""Run Treasure Hunter G route segments through the snesrecomp Lua bridge.

Starts the Lua-enabled build headless and unpaced, paused at frame 0, loads
thg.lua, then runs each segment as a run coroutine. Every segment prints its
output; a segment that errors or times out is a FAIL. Checkpoints are saved
after each passing segment when --checkpoints is given.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "snesrecomp" / "tools"))
from lua_tcp import LuaClient  # noqa: E402


def connect(port, proc, timeout=30):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if proc.poll() is not None:
            raise SystemExit("game exited before the Lua bridge came up (see its log)")
        try:
            return LuaClient(port=port)
        except OSError:
            time.sleep(0.1)
    raise SystemExit("Lua bridge did not come up")


def run_segment(c, source, timeout):
    result = c.run(source)
    deadline = time.monotonic() + timeout
    while True:
        st = c.command("status")
        out = st.get("output", "")
        if out:
            print("  " + out.replace("\n", "\n  "), end="")
        if st.get("error"):
            raise RuntimeError(st["error"])
        if not st.get("running"):
            return st
        if time.monotonic() > deadline:
            raise TimeoutError("wall-clock timeout")


def ensure_config(data):
    """Headless Lua runs need the reference PPU: the dummy video driver has no OpenGL."""
    cfg = Path(data) / "config.ini"
    src = HERE.parents[2] / "build" / "config.ini"
    if not cfg.exists() and src.exists():
        shutil.copy(src, cfg)
    if cfg.exists():
        text = cfg.read_text(encoding="utf-8", errors="replace")
        text = re.sub(r"(?mi)^(\s*NewRenderer\s*=\s*)1\s*$", r"\g<1>0", text)
        if re.search(r"(?mi)^\s*OutputMethod\s*=", text):
            text = re.sub(r"(?mi)^(\s*OutputMethod\s*=\s*).*$", r"\g<1>SDL-Software", text)
        elif re.search(r"(?mi)^\s*\[Graphics\]\s*$", text):
            text = re.sub(r"(?mi)^(\s*\[Graphics\]\s*$\n?)",
                          r"\g<1>OutputMethod = SDL-Software\n", text, count=1)
        else:
            text = "[Graphics]\nOutputMethod = SDL-Software\nNewRenderer = 0\n\n" + text
        cfg.write_text(text, encoding="utf-8")


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--exe", required=True)
    ap.add_argument("--rom", required=True)
    ap.add_argument("--data", required=True)
    ap.add_argument("--state")
    ap.add_argument("--port", type=int, default=4380)
    ap.add_argument("--checkpoints")
    ap.add_argument("--timeout", type=float, default=600,
                    help="wall-clock seconds per segment")
    ap.add_argument("--capture-out")
    ap.add_argument("--capture-size", default="256x224")
    ap.add_argument("--helper", default=str(HERE / "thg.lua"))
    ap.add_argument("segments", nargs="+")
    a = ap.parse_args()

    os.makedirs(a.data, exist_ok=True)
    if a.checkpoints:
        os.makedirs(a.checkpoints, exist_ok=True)
    ensure_config(a.data)
    env = dict(os.environ,
               SDL_AUDIODRIVER="dummy",
               SDL_VIDEODRIVER="dummy",
               LUA_PORT=str(a.port),
               SNESRECOMP_LUA_PORT=str(a.port),
               SNESRECOMP_LUA_PAUSED="1")
    cmd = [str(Path(a.exe).resolve()), "--no-launcher", "--rom", a.rom,
           "--data-dir", a.data, "--unpaced"]
    if a.state:
        cmd += ["--load-state", a.state]
    if a.capture_out:
        cmd += ["--capture-out", str(Path(a.capture_out).resolve())]
    if a.capture_size:
        cmd += ["--capture-size", a.capture_size]
    log = open(os.path.join(a.data, "game.log"), "w")
    proc = subprocess.Popen(cmd, env=env, stdout=log, stderr=subprocess.STDOUT)
    t0, ok = time.monotonic(), True
    try:
        with connect(a.port, proc) as c:
            if Path(a.helper).exists():
                c.eval(Path(a.helper).read_text(encoding="utf-8"))
            for seg in a.segments:
                name = Path(seg).stem
                start = c.command("status")["frame"]
                print(f"== {name} ==")
                try:
                    run_segment(c, Path(seg).read_text(encoding="utf-8"), a.timeout)
                except Exception as exc:
                    print(f"FAIL {name}: {exc} (frame {c.command('status')['frame']})")
                    ok = False
                    break
                st = c.command("status")
                print(f"done {name}: {int(st['frame']) - int(start)} frames")
                if a.checkpoints:
                    os.makedirs(a.checkpoints, exist_ok=True)
                    path = str(Path(a.checkpoints, name + ".sav").resolve()).replace("\\", "/")
                    try:
                        run_segment(c, f'savestate.save("{path}"); emu.frameadvance()', 60)
                    except Exception as exc:
                        print(f"FAIL {name}: checkpoint: {exc}")
                        ok = False
                        break
                    if not os.path.exists(path):
                        print(f"FAIL {name}: checkpoint not written")
                        ok = False
                        break
            if ok:
                c.run("client.exit(); emu.frameadvance()")
                try:
                    proc.wait(timeout=30)
                    print(f"exit: host quit with code {proc.returncode}")
                except subprocess.TimeoutExpired:
                    print("FAIL exit: host did not quit")
                    ok = False
                log.flush()
                text = Path(a.data, "game.log").read_text(encoding="utf-8", errors="replace")
                misses = [int(x) for x in re.findall(r'"dispatch_misses":(\d+)', text)]
                if misses and misses[-1] != 0:
                    print(f"FAIL dispatch_misses={misses[-1]}")
                    ok = False
                else:
                    print("dispatch_misses: " + (str(misses[-1]) if misses else "not reported"))
    finally:
        if proc.poll() is None:
            proc.kill()
        log.close()
    print(f"{'PASS' if ok else 'FAIL'} route ({time.monotonic() - t0:.1f}s)")
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()