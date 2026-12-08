"""Authenticating HTTP CONNECT proxy for RetroZilla network tests (Card 243).

Supports CONNECT host:port tunneling with optional Proxy-Authorization: Basic
authentication (issuing 407 Proxy Authentication Required when credentials are
missing or invalid), and logs every CONNECT attempt and its headers.

Python 3 standard library only.
"""

from __future__ import annotations

import base64
import selectors
import socket
import socketserver
import threading


class _ProxyHandler(socketserver.BaseRequestHandler):
    """Handles a single client connection to the authenticating CONNECT proxy."""

    def handle(self):
        sock = self.request
        sock.settimeout(15.0)
        raw_head = self._read_http_head(sock)
        if not raw_head:
            return
        lines = raw_head.split(b"\r\n")
        if not lines:
            return
        req_line = lines[0].decode("latin1", "replace")
        parts = req_line.split()
        if len(parts) < 2:
            return
        method, target = parts[0].upper(), parts[1]

        headers = []
        proxy_auth = None
        for line in lines[1:]:
            if not line or b":" not in line:
                continue
            k, v = line.split(b":", 1)
            ks = k.decode("latin1", "replace").strip()
            vs = v.decode("latin1", "replace").strip()
            headers.append([ks, vs])
            if ks.lower() == "proxy-authorization":
                proxy_auth = vs

        if method != "CONNECT":
            self.server.record_event(
                {
                    "method": method,
                    "target": target,
                    "status": 405,
                    "auth_ok": False,
                    "headers": headers,
                }
            )
            sock.sendall(
                b"HTTP/1.1 405 Method Not Allowed\r\n"
                b"Content-Length: 0\r\n"
                b"Connection: close\r\n\r\n"
            )
            return

        required = self.server.expected_auth_header
        if required is not None and proxy_auth != required:
            self.server.record_event(
                {
                    "method": "CONNECT",
                    "target": target,
                    "status": 407,
                    "auth_ok": False,
                    "headers": headers,
                }
            )
            sock.sendall(
                b"HTTP/1.1 407 Proxy Authentication Required\r\n"
                b'Proxy-Authenticate: Basic realm="rz-proxy"\r\n'
                b"Content-Length: 0\r\n"
                b"Connection: close\r\n\r\n"
            )
            return

        host, port = self._parse_host_port(target)
        if not host or port <= 0:
            sock.sendall(
                b"HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"
            )
            return

        try:
            upstream = socket.create_connection((host, port), timeout=10.0)
        except OSError:
            self.server.record_event(
                {
                    "method": "CONNECT",
                    "target": target,
                    "status": 502,
                    "auth_ok": True,
                    "headers": headers,
                }
            )
            sock.sendall(
                b"HTTP/1.1 502 Bad Gateway\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"
            )
            return

        self.server.record_event(
            {
                "method": "CONNECT",
                "target": target,
                "host": host,
                "port": port,
                "status": 200,
                "auth_ok": True,
                "headers": headers,
            }
        )
        try:
            sock.sendall(b"HTTP/1.1 200 Connection Established\r\n\r\n")
            self._relay(sock, upstream)
        finally:
            try:
                upstream.close()
            except OSError:
                pass

    def _read_http_head(self, sock):
        buf = bytearray()
        while b"\r\n\r\n" not in buf and len(buf) < 65536:
            try:
                chunk = sock.recv(4096)
            except OSError:
                return None
            if not chunk:
                return None
            buf.extend(chunk)
        idx = buf.find(b"\r\n\r\n")
        if idx < 0:
            return None
        return bytes(buf[:idx])

    def _parse_host_port(self, target):
        if ":" not in target:
            return target, 443
        host, port_s = target.rsplit(":", 1)
        try:
            return host.strip("[]"), int(port_s)
        except ValueError:
            return None, 0

    def _relay(self, a, b):
        sel = selectors.DefaultSelector()
        try:
            sel.register(a, selectors.EVENT_READ, b)
            sel.register(b, selectors.EVENT_READ, a)
            while True:
                events = sel.select(timeout=15.0)
                if not events:
                    break
                for key, _ in events:
                    src = key.fileobj
                    dst = key.data
                    try:
                        data = src.recv(16384)
                    except OSError:
                        return
                    if not data:
                        return
                    try:
                        dst.sendall(data)
                    except OSError:
                        return
        finally:
            sel.close()


class RZAuthProxyServer(socketserver.ThreadingTCPServer):
    """Threading TCP CONNECT proxy with optional Basic authentication."""

    daemon_threads = True
    allow_reuse_address = True

    def __init__(self, bind_address=("127.0.0.1", 0), auth_creds=None):
        self.auth_creds = auth_creds
        if auth_creds is not None:
            raw = ("%s:%s" % auth_creds).encode("utf-8")
            self.expected_auth_header = "Basic " + base64.b64encode(raw).decode("ascii")
        else:
            self.expected_auth_header = None
        self._lock = threading.Lock()
        self._events = []
        super().__init__(bind_address, _ProxyHandler)

    def record_event(self, event):
        with self._lock:
            self._events.append(event)

    def events(self):
        with self._lock:
            return [dict(e) for e in self._events]

    def reset_events(self):
        with self._lock:
            self._events.clear()
