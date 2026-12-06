#!/usr/bin/env python3
"""RetroZilla opt-in real-site scoreboard (kanban card 115).

Loads each URL in tests/sites.txt in a fresh browser profile under Xvfb,
takes a screenshot, records crash status (and a gdb backtrace when the
browser dies), and writes everything OUTSIDE the source tree under
/tmp/rz-scoreboard/<timestamp>/. Each run is compared with the previous
one. Live sites change; this informs priorities and never gates merges.

Usage:
  python3 scripts/site_scoreboard.py [--sites FILE] [--out DIR]
                                      [--wait SECONDS] [--only SUBSTR]
"""

import argparse
import datetime
import glob
import json
import os
import shutil
import signal
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN = os.path.join(ROOT, "obj-linux-release", "dist", "bin")
RETROZILLA = os.path.join(BIN, "retrozilla")
RUN_MOZILLA = os.path.join(BIN, "run-mozilla.sh")
SITES = os.path.join(ROOT, "tests", "sites.txt")

VIEW_W, VIEW_H = 1024, 768


def load_sites(path, only):
    sites = []
    with open(path) as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            if only and only not in line:
                continue
            sites.append(line)
    return sites


def launch(display, home, url, log_path):
    env = dict(os.environ, HOME=home, DISPLAY=display,
               MOZILLA_FIVE_HOME=BIN, LD_LIBRARY_PATH=BIN)
    log = open(log_path, "wb")
    proc = subprocess.Popen([RUN_MOZILLA, RETROZILLA, "-no-remote", "-profile",
                             os.path.join(home, "prof"), url],
                            env=env, stdout=log, stderr=subprocess.STDOUT,
                            cwd=home, preexec_fn=os.setsid)
    return proc, log


def screenshot(display, path):
    env = dict(os.environ, DISPLAY=display)
    subprocess.run(["import", "-window", "root", "png:" + path],
                   env=env, timeout=30, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)


def image_mean(path):
    """Mean pixel value 0..1 via ImageMagick; ~1.0 means an all-white shot."""
    try:
        out = subprocess.check_output(
            ["identify", "-format", "%[fx:mean]", path], timeout=30,
            stderr=subprocess.DEVNULL, text=True)
        return float(out.strip())
    except Exception:
        return None


def crash_backtrace(display, home, url, log_path):
    """Re-run one crashed site under gdb to capture top stack frames."""
    env = dict(os.environ, HOME=home, DISPLAY=display,
               MOZILLA_FIVE_HOME=BIN, LD_LIBRARY_PATH=BIN)
    log = open(log_path, "wb")
    binary = os.path.join(BIN, "retrozilla-bin")
    if not os.path.exists(binary):
        binary = RETROZILLA
    cmd = ["gdb", "-batch", "-ex", "run", "-ex", "bt 12", "-ex", "quit",
           "--args", binary, "-no-remote", "-profile",
           os.path.join(home, "prof2"), url]
    try:
        subprocess.run(cmd, env=env, cwd=home, stdout=log,
                       stderr=subprocess.STDOUT, timeout=180)
    except subprocess.TimeoutExpired:
        pass
    finally:
        log.close()
    frames = []
    try:
        with open(log_path, errors="replace") as f:
            for line in f:
                if line.startswith("#") and len(frames) < 12:
                    frames.append(line.strip())
    except OSError:
        pass
    return frames


def kill_tree(proc):
    if proc is None or proc.poll() is not None:
        return
    try:
        os.killpg(os.getpgid(proc.pid), signal.SIGTERM)
    except (ProcessLookupError, PermissionError):
        pass
    try:
        proc.wait(timeout=10)
    except subprocess.TimeoutExpired:
        try:
            os.killpg(os.getpgid(proc.pid), signal.SIGKILL)
        except (ProcessLookupError, PermissionError):
            pass


def run_site(display, url, outdir, wait):
    name = "".join(c if c.isalnum() else "-" for c in url)[:60]
    home = os.path.join(outdir, "home-" + name)
    os.makedirs(home, exist_ok=True)
    shot = os.path.join(outdir, name + ".png")
    log_path = os.path.join(outdir, name + ".log")
    proc, log = launch(display, home, url, log_path)
    crashed = False
    try:
        deadline = time.time() + wait
        while time.time() < deadline:
            rc = proc.poll()
            if rc is not None:
                crashed = True
                break
            time.sleep(1)
        if not crashed:
            screenshot(display, shot)
    finally:
        rc = proc.poll()
        kill_tree(proc)
        log.close()
    if crashed and rc is None:
        rc = proc.returncode
    status = "CRASH" if crashed else "OK"
    entry = {"url": url, "status": status, "exit": rc, "shot": name + ".png",
             "log": name + ".log", "stack": []}
    if os.path.exists(shot):
        mean = image_mean(shot)
        entry["mean"] = mean
        if not crashed and mean is not None and mean > 0.98:
            entry["status"] = "BLANK"
    if crashed:
        bt_log = os.path.join(outdir, name + ".gdb.log")
        entry["stack"] = crash_backtrace(display, home, url, bt_log)
        entry["gdb_log"] = name + ".gdb.log"
    return entry


def previous_run(out_root, current):
    runs = sorted(d for d in glob.glob(os.path.join(out_root, "*"))
                  if os.path.isdir(d)
                  and os.path.realpath(d) != os.path.realpath(os.path.join(out_root, current))
                  and os.path.exists(os.path.join(d, "results.json")))
    return runs[-1] if runs else None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sites", default=SITES)
    ap.add_argument("--out", default="/tmp/rz-scoreboard")
    ap.add_argument("--wait", type=int, default=20, help="seconds per site")
    ap.add_argument("--only", default=None, help="substring filter on URL")
    args = ap.parse_args()

    if not os.path.exists(RETROZILLA):
        print("ERROR: build outputs missing (%s)" % RETROZILLA)
        return 2
    sites = load_sites(args.sites, args.only)
    if not sites:
        print("ERROR: no sites matched")
        return 2

    stamp = datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%d-%H%M%S")
    outdir = os.path.join(args.out, stamp)
    os.makedirs(outdir, exist_ok=True)
    latest = os.path.join(args.out, "latest")
    if os.path.islink(latest) or os.path.exists(latest):
        os.remove(latest)
    os.symlink(stamp, latest)

    display = ":%d" % (90 + os.getpid() % 100)
    xvfb = subprocess.Popen(["Xvfb", display, "-screen", "0",
                             "%dx%dx24" % (VIEW_W, VIEW_H)],
                            stdout=subprocess.DEVNULL,
                            stderr=subprocess.DEVNULL)
    results = []
    try:
        time.sleep(2)
        for i, url in enumerate(sites):
            print("[%d/%d] %s" % (i + 1, len(sites), url), flush=True)
            results.append(run_site(display, url, outdir, args.wait))
    finally:
        xvfb.terminate()
        try:
            xvfb.wait(timeout=10)
        except subprocess.TimeoutExpired:
            xvfb.kill()

    summary = {"stamp": stamp, "sites": results}
    with open(os.path.join(outdir, "results.json"), "w") as f:
        json.dump(summary, f, indent=1)

    prev = previous_run(args.out, stamp)
    prev_map = {}
    if prev:
        with open(os.path.join(prev, "results.json")) as f:
            prev_map = {s["url"]: s for s in json.load(f)["sites"]}

    print("\n%-52s %-6s %-6s %s" % ("URL", "NOW", "PREV", "CHANGE"))
    for s in results:
        p = prev_map.get(s["url"])
        pstat = p["status"] if p else "-"
        change = "" if not p else ("same" if p["status"] == s["status"] else "CHANGED")
        print("%-52s %-6s %-6s %s" % (s["url"][:52], s["status"], pstat, change))
        if s["status"] == "CRASH" and s["stack"]:
            for fr in s["stack"][:5]:
                print("    " + fr)
    print("\nartifacts: %s" % outdir)
    if prev:
        print("compared with: %s" % prev)
    return 0


if __name__ == "__main__":
    sys.exit(main())
