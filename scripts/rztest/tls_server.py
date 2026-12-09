"""Shared plain-HTTP and TLS loopback test servers for rzTests (Card 242).

Both RZHttpServer and RZTlsServer share RZTestRequestHandler, reporter
injection, report POST collection, and the per-test ObservationLog endpoints:
  - GET  /__rz/log        -> JSON {token, connection_count, connections, requests}
  - GET  /__rz/log/reset  -> clears token entries, returns JSON {ok, token}
  - GET/POST /__rz/echo   -> lightweight loopback subresource recorded in obslog
  - POST /__rz_report     -> collects injected page assertion text

Python 3 standard library only.
"""

from __future__ import annotations

import http.server
import json
import mimetypes
import os
import re
import ssl
import threading
import time
import urllib.parse

from .obslog import ObservationLog, extract_token

_REPO_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DEFAULT_FIXTURES_DIR = os.path.join(_REPO_ROOT, "tests", "fixtures", "tls")
DEFAULT_CERTFILE = os.path.join(DEFAULT_FIXTURES_DIR, "server.cert.pem")
DEFAULT_KEYFILE = os.path.join(DEFAULT_FIXTURES_DIR, "server.key.pem")
DEFAULT_ALPN_PROTOCOLS = ("http/1.1",)

REPORT_PATH = "/__rz_report"
OBS_LOG_PATH = "/__rz/log"
OBS_LOG_RESET_PATH = "/__rz/log/reset"
OBS_ECHO_PATH = "/__rz/echo"

# Injected at the top of <head> (so that errors in the page's own scripts are
# seen). Must stay ES3 so that a regression in newer syntax cannot take the
# reporter down with it. Text nodes are joined with newlines because some pages
# append one <div> per assertion.
COLLECTOR = """<script type="text/javascript">
(function() {
  var errors = [];
  window.onerror = function(msg, url, line) {
    errors.push("UNCAUGHT: " + msg + " (line " + line + ")");
    return false;
  };
  function gather(node, acc) {
    var c;
    if (node.nodeType == 3) { acc.push(node.nodeValue); return; }
    for (c = node.firstChild; c; c = c.nextSibling) gather(c, acc);
  }
  function send() {
    var ids = ["out", "results"], acc = [], i, el, x;
    for (i = 0; i < ids.length; i++) {
      el = document.getElementById(ids[i]);
      if (el) gather(el, acc);
    }
    x = new XMLHttpRequest();
    x.open("POST", "%s?page=" + encodeURIComponent("@PAGE@"), true);
    x.send(acc.concat(errors).join("\\n"));
  }
  window.setTimeout(send, 100);
  window.setInterval(send, 200);
})();
</script>
""" % REPORT_PATH


def inject(body, name):
    """Insert the collector after <head>, else after the doctype, else first.
    Never ahead of the doctype: that would switch the page to quirks mode."""
    script = COLLECTOR.replace("@PAGE@", name).encode("utf-8")
    m = (re.search(rb"<head[^>]*>", body, re.I) or
         re.search(rb"<!DOCTYPE[^>]*>", body, re.I))
    at = m.end() if m else 0
    return body[:at] + script + body[at:]


class RZTestRequestHandler(http.server.SimpleHTTPRequestHandler):
    """Shared request handler for both plain-HTTP and TLS loopback servers."""

    def __init__(self, *args, **kwargs):
        server = args[2] if len(args) >= 3 else kwargs.get("server")
        directory = getattr(server, "directory", None) or os.getcwd()
        super().__init__(*args, directory=directory, **kwargs)

    def setup(self):
        super().setup()
        self._conn_id = self.server.next_conn_id()

    def log_message(self, fmt, *args):
        pass

    def _conn_info(self):
        conn = self.connection
        if isinstance(conn, ssl.SSLSocket):
            cipher_tuple = None
            try:
                cipher_tuple = conn.cipher()
            except OSError:
                cipher_tuple = None
            alpn = None
            try:
                alpn = conn.selected_alpn_protocol()
            except (AttributeError, OSError):
                alpn = None
            version = None
            try:
                version = conn.version()
            except OSError:
                version = None
            return {
                "tls": True,
                "tls_version": version,
                "alpn": alpn,
                "cipher": cipher_tuple[0] if cipher_tuple else None,
            }
        return {
            "tls": False,
            "tls_version": None,
            "alpn": None,
            "cipher": None,
        }

    def _record_observation(self, method, body_bytes=b""):
        token = extract_token(self.path, self.headers)
        info = self._conn_info()
        self.server.obslog.record_connection(
            token,
            self._conn_id,
            tls=info["tls"],
            tls_version=info["tls_version"],
            alpn=info["alpn"],
            cipher=info["cipher"],
        )
        self.server.obslog.record_request(
            token,
            method,
            self.path,
            self.headers.items(),
            body_bytes,
        )
        return token

    def _send_json(self, status, payload):
        body = (json.dumps(payload, sort_keys=True) + "\n").encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def _read_body(self):
        try:
            length = int(self.headers.get("Content-Length") or 0)
        except ValueError:
            length = 0
        if length <= 0:
            return b""
        return self.rfile.read(length)

    def do_GET(self):
        parts = urllib.parse.urlsplit(self.path)
        if parts.path == OBS_LOG_PATH:
            token = extract_token(self.path, self.headers)
            self._send_json(200, self.server.obslog.snapshot(token))
            return
        if parts.path == OBS_LOG_RESET_PATH:
            token = extract_token(self.path, self.headers)
            self.server.obslog.reset(token)
            self._send_json(200, {"ok": True, "token": token})
            return
        if parts.path == OBS_ECHO_PATH:
            self._record_observation("GET", b"")
            self._send_json(200, {"ok": True, "method": "GET", "path": self.path})
            return

        self._record_observation("GET", b"")

        name = urllib.parse.unquote(parts.path)[1:]
        path = os.path.join(self.server.directory, name)
        if "/" in name or not os.path.isfile(path):
            return super().do_GET()
        if name.endswith((".htm", ".html")):
            with open(path, "rb") as fh:
                body = inject(fh.read(), name)
        elif name.endswith(".js"):
            # RetroZilla (card 109): serve the JS file wrapped in a page with a
            # print() shim so it can run in the browser and report like .htm tests.
            with open(path, "rb") as fh:
                code = fh.read().decode("utf-8", "replace")
            code = code.replace("</script", "<\\/script")
            page = (
                '<!DOCTYPE html><html><head><meta charset="utf-8">'
                '<script>window.print = function (s) {'
                'var d = document.getElementById("out");'
                'd.appendChild(document.createTextNode(String(s)));'
                'd.appendChild(document.createTextNode("\\n"));};'
                '</script></head><body><div id="out"></div>'
                '<script>try {\n' + code + '\n} catch (e) {'
                'var d = document.getElementById("out");'
                'd.appendChild(document.createTextNode("UNCAUGHT: " + e));}'
                '</script></body></html>'
            )
            body = inject(page.encode("utf-8"), name)
        else:
            qs = urllib.parse.parse_qs(parts.query)
            if "__rz_chunk" in qs:
                try:
                    chunk_size = int(qs["__rz_chunk"][0])
                except ValueError:
                    chunk_size = 0
                if 1 <= chunk_size <= 4096:
                    with open(path, "rb") as fh:
                        body = fh.read()
                    ctype = mimetypes.guess_type(path)[0] or "application/octet-stream"
                    self.send_response(200)
                    self.send_header("Content-Type", ctype)
                    self.send_header("Content-Length", str(len(body)))
                    self.send_header("Cache-Control", "no-store")
                    self.end_headers()
                    for off in range(0, len(body), chunk_size):
                        self.wfile.write(body[off:off + chunk_size])
                        self.wfile.flush()
                        time.sleep(0.002)
                    return
            return super().do_GET()
        self.send_response(200)
        self.send_header("Content-Type", "text/html")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def do_POST(self):
        parts = urllib.parse.urlsplit(self.path)
        raw = self._read_body()
        if parts.path == REPORT_PATH:
            page = urllib.parse.parse_qs(parts.query).get("page", [""])[0]
            self.server.set_report(page, raw.decode("utf-8", "replace"))
            self.send_response(204)
            self.end_headers()
            return
        self._record_observation("POST", raw)
        if parts.path == OBS_ECHO_PATH:
            self._send_json(
                200,
                {
                    "ok": True,
                    "method": "POST",
                    "path": self.path,
                    "body_length": len(raw),
                },
            )
            return
        self.send_error(404)

    def do_HEAD(self):
        parts = urllib.parse.urlsplit(self.path)
        if parts.path not in (OBS_LOG_PATH, OBS_LOG_RESET_PATH, REPORT_PATH):
            self._record_observation("HEAD", b"")
        if parts.path == OBS_ECHO_PATH:
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            return
        return super().do_HEAD()

    def do_PUT(self):
        raw = self._read_body()
        self._record_observation("PUT", raw)
        parts = urllib.parse.urlsplit(self.path)
        if parts.path == OBS_ECHO_PATH:
            self._send_json(200, {"ok": True, "method": "PUT", "body_length": len(raw)})
            return
        self.send_error(404)

    def do_DELETE(self):
        raw = self._read_body()
        self._record_observation("DELETE", raw)
        parts = urllib.parse.urlsplit(self.path)
        if parts.path == OBS_ECHO_PATH:
            self._send_json(200, {"ok": True, "method": "DELETE", "body_length": len(raw)})
            return
        self.send_error(404)


class RZHttpServer(http.server.ThreadingHTTPServer):
    """Plain-HTTP loopback server with report collection and observation log."""

    daemon_threads = True
    allow_reuse_address = True
    scheme = "http"

    def __init__(self, directory=None, bind_address=("127.0.0.1", 0), handler_cls=RZTestRequestHandler):
        self.directory = directory or os.getcwd()
        self.reports = {}
        self.lock = threading.Lock()
        self._conn_seq = 0
        self.obslog = ObservationLog()
        super().__init__(bind_address, handler_cls)

    def next_conn_id(self):
        with self.lock:
            self._conn_seq += 1
            return self._conn_seq

    def set_report(self, page, text):
        with self.lock:
            self.reports[page] = text

    def get_report(self, page):
        with self.lock:
            return self.reports.get(page)

    def pop_report(self, page):
        with self.lock:
            return self.reports.pop(page, None)

    def page_url(self, name, token=None):
        base = "%s://127.0.0.1:%d/%s" % (
            self.scheme,
            self.server_address[1],
            urllib.parse.quote(name),
        )
        if token:
            return "%s?__rz_token=%s" % (base, urllib.parse.quote(token))
        return base


class RZTlsServer(RZHttpServer):
    """TLS loopback server sharing RZTestRequestHandler and ObservationLog."""

    scheme = "https"

    def __init__(
        self,
        directory=None,
        certfile=DEFAULT_CERTFILE,
        keyfile=DEFAULT_KEYFILE,
        alpn_protocols=DEFAULT_ALPN_PROTOCOLS,
        bind_address=("127.0.0.1", 0),
        handler_cls=RZTestRequestHandler,
    ):
        self.certfile = certfile
        self.keyfile = keyfile
        self.alpn_protocols = list(alpn_protocols) if alpn_protocols is not None else []
        super().__init__(directory=directory, bind_address=bind_address, handler_cls=handler_cls)

        ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        ctx.load_cert_chain(certfile=self.certfile, keyfile=self.keyfile)
        if self.alpn_protocols:
            ctx.set_alpn_protocols(self.alpn_protocols)
        self.ssl_context = ctx
        self.socket = ctx.wrap_socket(
            self.socket,
            server_side=True,
            do_handshake_on_connect=False,
        )

    def finish_request(self, request, client_address):
        try:
            request.do_handshake()
        except (ssl.SSLError, OSError):
            return
        super().finish_request(request, client_address)
