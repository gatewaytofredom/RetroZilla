#!/usr/bin/env python3
"""
RetroZilla LAN Crash Collector & Auto-Symbolicator Server.

Listens on 0.0.0.0:9999 for HTTP POST /crash reports from RetroZilla Win32
builds, automatically symbolicates every module+0xOFFSET line using
i686-w64-mingw32-addr2line against the unstripped obj-win32-pentium2 binaries,
and writes timestamped logs to retrozilla/crash-reports/.
"""

import datetime
import http.server
import os
import re
import subprocess
import sys

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIND_HOST = os.environ.get("CRASH_SERVER_HOST", "0.0.0.0")
BIND_PORT = int(os.environ.get("CRASH_SERVER_PORT", "9999"))
DIST_BIN = os.environ.get(
    "RETROZILLA_SYMBOLS_BIN",
    os.path.join(REPO_ROOT, "obj-win32-pentium2", "dist", "bin"),
)
LOG_DIR = os.environ.get(
    "RETROZILLA_CRASH_LOG_DIR",
    os.path.join(REPO_ROOT, "crash-reports"),
)

MOD_OFFSET_RE = re.compile(r"([A-Za-z0-9_.-]+\.(?:dll|exe))\+0x([0-9A-Fa-f]+)")
_IMAGE_BASE_CACHE = {}


def find_unstripped_binary(mod_name):
    lower = mod_name.lower()
    candidates = [
        os.path.join(DIST_BIN, mod_name),
        os.path.join(DIST_BIN, lower),
        os.path.join(DIST_BIN, "components", mod_name),
        os.path.join(DIST_BIN, "components", lower),
    ]
    for path in candidates:
        if os.path.exists(path):
            return os.path.realpath(path)
    return None


def get_image_base(bin_path):
    if bin_path in _IMAGE_BASE_CACHE:
        return _IMAGE_BASE_CACHE[bin_path]
    try:
        out = subprocess.check_output(
            ["i686-w64-mingw32-objdump", "-p", bin_path],
            text=True,
            stderr=subprocess.DEVNULL,
            timeout=5,
        )
        for line in out.splitlines():
            if "ImageBase" in line:
                parts = line.split()
                base = int(parts[-1], 16)
                _IMAGE_BASE_CACHE[bin_path] = base
                return base
    except Exception:
        pass
    _IMAGE_BASE_CACHE[bin_path] = None
    return None


def symbolicate_frame(mod_name, offset_hex):
    bin_path = find_unstripped_binary(mod_name)
    if not bin_path:
        return None
    base = get_image_base(bin_path)
    if base is None:
        return None
    addr = hex(base + int(offset_hex, 16))
    try:
        out = subprocess.check_output(
            ["i686-w64-mingw32-addr2line", "-f", "-C", "-e", bin_path, addr],
            text=True,
            stderr=subprocess.DEVNULL,
            timeout=5,
        ).strip()
        lines = [l.strip() for l in out.splitlines() if l.strip()]
        if len(lines) >= 2:
            return f"{lines[0]} ({lines[1]})"
        if lines:
            return lines[0]
    except Exception:
        pass
    return None


def symbolicate_report(raw_text):
    out_lines = []
    for line in raw_text.splitlines():
        m = MOD_OFFSET_RE.search(line)
        if m:
            sym = symbolicate_frame(m.group(1), m.group(2))
            if sym:
                out_lines.append(f"{line}  ==>  {sym}")
                continue
        out_lines.append(line)
    return "\n".join(out_lines) + "\n"


class CrashHandler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path == "/health":
            body = b"OK\n"
            self.send_response(200)
            self.send_header("Content-Type", "text/plain")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
        else:
            self.send_response(404)
            self.end_headers()

    def do_POST(self):
        length = int(self.headers.get("Content-Length", "0"))
        raw = self.rfile.read(min(length, 65536)).decode("latin1", errors="replace")
        now = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
        os.makedirs(LOG_DIR, exist_ok=True)
        log_path = os.path.join(LOG_DIR, f"crash-{now}.log")

        symbolicated = symbolicate_report(raw)
        header = (
            f"=== RetroZilla Crash Report ({now}) from {self.client_address[0]} ===\n"
        )
        full = header + symbolicated
        with open(log_path, "w", encoding="utf-8") as fh:
            fh.write(full)

        print(full, flush=True)
        print(f"Saved crash report to {log_path}", flush=True)

        resp = b"RECEIVED\n"
        self.send_response(200)
        self.send_header("Content-Type", "text/plain")
        self.send_header("Content-Length", str(len(resp)))
        self.end_headers()
        self.wfile.write(resp)

    def log_message(self, fmt, *args):
        sys.stderr.write(f"[crash_server] {self.client_address[0]} - {fmt % args}\n")


def main():
    os.makedirs(LOG_DIR, exist_ok=True)
    server = http.server.HTTPServer((BIND_HOST, BIND_PORT), CrashHandler)
    print(
        f"RetroZilla Crash Collector listening on http://{BIND_HOST}:{BIND_PORT}/crash "
        f"(logs -> {LOG_DIR})",
        flush=True,
    )
    server.serve_forever()


if __name__ == "__main__":
    main()
