#!/usr/bin/env python3
"""Shared Xvfb display allocator for parallel RetroZilla test runners (card 140).

Uses `Xvfb -displayfd <fd>` so the X server picks a guaranteed-free display
number and signals readiness the instant it is accepting connections. This
eliminates hardcoded display collisions (e.g. `:77`) across concurrent workers
and git worktrees, and avoids blind startup sleeps.

Python 3 standard library only.
"""

import os
import select
import signal
import subprocess
import time


def start_xvfb(width=1024, height=768, depth=24, timeout=15.0):
    """Launch an isolated Xvfb server and return (Popen, display_str).

    Raises RuntimeError if Xvfb exits early or does not report a display
    within `timeout` seconds.
    """
    rfd, wfd = os.pipe()
    proc = None
    try:
        cmd = [
            "Xvfb",
            "-displayfd", str(wfd),
            "-screen", "0", "%dx%dx%d" % (width, height, depth),
            "-nolisten", "tcp",
        ]
        proc = subprocess.Popen(
            cmd,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            pass_fds=(wfd,),
            preexec_fn=os.setsid,
        )
        os.close(wfd)
        wfd = -1

        buf = b""
        deadline = time.time() + timeout
        while b"\n" not in buf:
            rem = deadline - time.time()
            if rem <= 0:
                raise RuntimeError("Xvfb timed out waiting for -displayfd")
            ready, _, _ = select.select([rfd], [], [], min(0.25, rem))
            if ready:
                chunk = os.read(rfd, 64)
                if not chunk:
                    raise RuntimeError("Xvfb exited before reporting display (rc=%s)" % proc.poll())
                buf += chunk
            elif proc.poll() is not None:
                raise RuntimeError("Xvfb exited early (rc=%s)" % proc.returncode)

        disp_num = buf.decode("ascii", "replace").strip().splitlines()[0].strip()
        if not disp_num.isdigit():
            raise RuntimeError("Unexpected Xvfb displayfd output: %r" % disp_num)
        return proc, ":" + disp_num
    except Exception:
        if proc is not None:
            stop_xvfb(proc)
        raise
    finally:
        if wfd >= 0:
            try:
                os.close(wfd)
            except OSError:
                pass
        try:
            os.close(rfd)
        except OSError:
            pass


def stop_xvfb(proc):
    """Cleanly terminate an Xvfb process started by start_xvfb()."""
    if proc is None:
        return
    if proc.poll() is None:
        try:
            os.killpg(os.getpgid(proc.pid), signal.SIGTERM)
        except OSError:
            try:
                proc.terminate()
            except OSError:
                pass
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            try:
                os.killpg(os.getpgid(proc.pid), signal.SIGKILL)
            except OSError:
                try:
                    proc.kill()
                except OSError:
                    pass
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                pass
