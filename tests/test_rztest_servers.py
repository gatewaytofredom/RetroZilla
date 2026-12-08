#!/usr/bin/env python3
"""Unit tests for scripts/rztest (HTTP/TLS loopback servers + observation log, Card 242).

Uses Python 3 standard library only (ssl, socket, http.client, threading, unittest).
"""

from __future__ import annotations

import hashlib
import http.client
import json
import os
import socket
import ssl
import sys
import tempfile
import threading
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, "scripts"))

import run_modern_tests as rmt  # noqa: E402
from rztest import (  # noqa: E402
    DEFAULT_CERTFILE,
    DEFAULT_KEYFILE,
    OBS_ECHO_PATH,
    OBS_LOG_PATH,
    OBS_LOG_RESET_PATH,
    REPORT_PATH,
    RZHttpServer,
    RZTlsServer,
)

CA_CERTFILE = os.path.join(REPO, "tests", "fixtures", "tls", "ca.cert.pem")


def _raw_http_exchange(sock, raw_request):
    """Send a raw HTTP/1.1 request over sock and return (status_line, body_bytes)."""
    sock.sendall(raw_request)
    chunks = []
    while True:
        data = sock.recv(4096)
        if not data:
            break
        chunks.append(data)
    resp = b"".join(chunks)
    head, _, body = resp.partition(b"\r\n\r\n")
    status_line = head.split(b"\r\n", 1)[0].decode("ascii", "replace")
    return status_line, body


class RZTestServersTests(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory(prefix="rztest_srv_")
        self.docroot = self._tmp.name
        with open(os.path.join(self.docroot, "sample.htm"), "w", encoding="utf-8") as fh:
            fh.write("<!DOCTYPE html><html><head><title>T</title></head><body><div id='out'></div></body></html>")

        self.http_srv = RZHttpServer(directory=self.docroot)
        self.http_thread = threading.Thread(target=self.http_srv.serve_forever, daemon=True)
        self.http_thread.start()

        self.tls_srv = RZTlsServer(
            directory=self.docroot,
            certfile=DEFAULT_CERTFILE,
            keyfile=DEFAULT_KEYFILE,
        )
        self.tls_thread = threading.Thread(target=self.tls_srv.serve_forever, daemon=True)
        self.tls_thread.start()

        self.client_ctx = ssl.create_default_context(cafile=CA_CERTFILE)

    def tearDown(self):
        self.http_srv.shutdown()
        self.http_srv.server_close()
        self.tls_srv.shutdown()
        self.tls_srv.server_close()
        self._tmp.cleanup()

    def _tls_connect(self, alpn_protocols=None):
        ctx = ssl.create_default_context(cafile=CA_CERTFILE)
        if alpn_protocols is not None:
            ctx.set_alpn_protocols(list(alpn_protocols))
        raw = socket.create_connection(("127.0.0.1", self.tls_srv.server_address[1]), timeout=5)
        return ctx.wrap_socket(raw, server_hostname="localhost")

    def test_tls_alpn_recording_and_log_schema(self):
        body = b"hello retrozilla tls payload"
        expected_sha1 = hashlib.sha1(body).hexdigest()

        # Connect with ALPN http/1.1 using raw ssl client socket and POST to /__rz/echo.
        with self._tls_connect(alpn_protocols=["http/1.1"]) as ssock:
            self.assertEqual(ssock.selected_alpn_protocol(), "http/1.1")
            req = (
                "POST %s?token=tok_tls HTTP/1.1\r\n"
                "Host: localhost\r\n"
                "X-Custom-One: alpha\r\n"
                "X-Custom-Two: beta\r\n"
                "Content-Length: %d\r\n"
                "Connection: close\r\n\r\n"
            ) % (OBS_ECHO_PATH, len(body))
            status_line, resp_body = _raw_http_exchange(ssock, req.encode("ascii") + body)
            self.assertIn("200", status_line)
            echo = json.loads(resp_body.decode("utf-8"))
            self.assertTrue(echo["ok"])
            self.assertEqual(echo["body_length"], len(body))

        # Fetch /__rz/log over TLS and validate schema and recorded values.
        with self._tls_connect(alpn_protocols=["http/1.1"]) as ssock:
            req = (
                "GET %s?token=tok_tls HTTP/1.1\r\n"
                "Host: localhost\r\n"
                "Connection: close\r\n\r\n"
            ) % OBS_LOG_PATH
            status_line, resp_body = _raw_http_exchange(ssock, req.encode("ascii"))
            self.assertIn("200", status_line)
            log_data = json.loads(resp_body.decode("utf-8"))

        self.assertEqual(log_data["token"], "tok_tls")
        self.assertEqual(log_data["connection_count"], 1)
        self.assertEqual(len(log_data["connections"]), 1)
        conn_rec = log_data["connections"][0]
        self.assertTrue(conn_rec["tls"])
        self.assertIn(conn_rec["tls_version"], ("TLSv1.2", "TLSv1.3"))
        self.assertEqual(conn_rec["alpn"], "http/1.1")
        self.assertTrue(conn_rec["cipher"])

        # /__rz/log itself must NOT be recorded in requests.
        self.assertEqual(len(log_data["requests"]), 1)
        req_rec = log_data["requests"][0]
        self.assertEqual(req_rec["method"], "POST")
        self.assertEqual(req_rec["path"], "%s?token=tok_tls" % OBS_ECHO_PATH)
        self.assertEqual(req_rec["body_length"], len(body))
        self.assertEqual(req_rec["body_sha1"], expected_sha1)
        hdr_map = {k.lower(): v for k, v in req_rec["headers"]}
        self.assertEqual(hdr_map.get("x-custom-one"), "alpha")
        self.assertEqual(hdr_map.get("x-custom-two"), "beta")

    def test_tls_without_client_alpn_records_none(self):
        with self._tls_connect(alpn_protocols=None) as ssock:
            req = (
                "GET %s?token=tok_noalpn HTTP/1.1\r\n"
                "Host: localhost\r\n"
                "Connection: close\r\n\r\n"
            ) % OBS_ECHO_PATH
            status_line, _ = _raw_http_exchange(ssock, req.encode("ascii"))
            self.assertIn("200", status_line)

        snap = self.tls_srv.obslog.snapshot("tok_noalpn")
        self.assertEqual(snap["connection_count"], 1)
        self.assertTrue(snap["connections"][0]["tls"])
        self.assertIsNone(snap["connections"][0]["alpn"])

    def test_http_obslog_schema_and_empty_body_sha1(self):
        conn = http.client.HTTPConnection("127.0.0.1", self.http_srv.server_address[1], timeout=5)
        try:
            conn.request("GET", "%s?__rz_token=tok_http" % OBS_ECHO_PATH, headers={"X-Plain": "yes"})
            resp = conn.getresponse()
            self.assertEqual(resp.status, 200)
            resp.read()
        finally:
            conn.close()

        conn = http.client.HTTPConnection("127.0.0.1", self.http_srv.server_address[1], timeout=5)
        try:
            conn.request("GET", "%s?token=tok_http" % OBS_LOG_PATH)
            resp = conn.getresponse()
            self.assertEqual(resp.status, 200)
            data = json.loads(resp.read().decode("utf-8"))
        finally:
            conn.close()

        self.assertEqual(data["token"], "tok_http")
        self.assertEqual(data["connection_count"], 1)
        self.assertFalse(data["connections"][0]["tls"])
        self.assertIsNone(data["connections"][0]["tls_version"])
        self.assertIsNone(data["connections"][0]["alpn"])
        self.assertEqual(len(data["requests"]), 1)
        r0 = data["requests"][0]
        self.assertEqual(r0["method"], "GET")
        self.assertEqual(r0["body_length"], 0)
        self.assertEqual(r0["body_sha1"], hashlib.sha1(b"").hexdigest())

    def test_per_test_token_isolation_under_concurrency_and_reset(self):
        tokens = ["job_a", "job_b", "job_c", "job_d"]
        errors = []

        def worker(tok):
            try:
                # 1. Load page with ?__rz_token=<tok>
                conn = http.client.HTTPSConnection(
                    "127.0.0.1",
                    self.tls_srv.server_address[1],
                    context=self.client_ctx,
                    timeout=5,
                )
                try:
                    conn.request("GET", "/sample.htm?__rz_token=%s" % tok)
                    r = conn.getresponse()
                    self.assertEqual(r.status, 200)
                    r.read()
                finally:
                    conn.close()

                # 2. Subresource using Referer scoping (no token in URL)
                conn = http.client.HTTPSConnection(
                    "127.0.0.1",
                    self.tls_srv.server_address[1],
                    context=self.client_ctx,
                    timeout=5,
                )
                try:
                    ref = "https://127.0.0.1:%d/sample.htm?__rz_token=%s" % (
                        self.tls_srv.server_address[1],
                        tok,
                    )
                    conn.request(
                        "GET",
                        OBS_ECHO_PATH,
                        headers={"Referer": ref, "X-Worker": tok},
                    )
                    r = conn.getresponse()
                    self.assertEqual(r.status, 200)
                    r.read()
                finally:
                    conn.close()
            except Exception as exc:
                errors.append(exc)

        threads = [threading.Thread(target=worker, args=(t,)) for t in tokens]
        for th in threads:
            th.start()
        for th in threads:
            th.join()
        self.assertEqual(errors, [])

        # Verify each token sees only its own 2 requests and custom header.
        for tok in tokens:
            snap = self.tls_srv.obslog.snapshot(tok)
            self.assertEqual(snap["token"], tok)
            self.assertEqual(len(snap["requests"]), 2)
            self.assertEqual(snap["connection_count"], 2)
            echo_reqs = [r for r in snap["requests"] if r["path"] == OBS_ECHO_PATH]
            self.assertEqual(len(echo_reqs), 1)
            hdrs = {k.lower(): v for k, v in echo_reqs[0]["headers"]}
            self.assertEqual(hdrs.get("x-worker"), tok)

        # Reset job_a via GET /__rz/log/reset and confirm job_b is untouched.
        with self._tls_connect(alpn_protocols=["http/1.1"]) as ssock:
            req = (
                "GET %s?token=job_a HTTP/1.1\r\n"
                "Host: localhost\r\n"
                "Connection: close\r\n\r\n"
            ) % OBS_LOG_RESET_PATH
            status_line, resp_body = _raw_http_exchange(ssock, req.encode("ascii"))
            self.assertIn("200", status_line)
            self.assertEqual(json.loads(resp_body.decode("utf-8")), {"ok": True, "token": "job_a"})

        snap_a = self.tls_srv.obslog.snapshot("job_a")
        self.assertEqual(snap_a["connection_count"], 0)
        self.assertEqual(snap_a["connections"], [])
        self.assertEqual(snap_a["requests"], [])

        snap_b = self.tls_srv.obslog.snapshot("job_b")
        self.assertEqual(len(snap_b["requests"]), 2)

    def test_shared_collector_injection_and_report_post_on_tls(self):
        conn = http.client.HTTPSConnection(
            "127.0.0.1",
            self.tls_srv.server_address[1],
            context=self.client_ctx,
            timeout=5,
        )
        try:
            conn.request("GET", "/sample.htm?__rz_token=tok_rep")
            resp = conn.getresponse()
            self.assertEqual(resp.status, 200)
            html = resp.read().decode("utf-8")
        finally:
            conn.close()

        self.assertTrue(html.startswith("<!DOCTYPE html>"))
        self.assertIn(REPORT_PATH, html)
        self.assertIn("sample.htm", html)

        conn = http.client.HTTPSConnection(
            "127.0.0.1",
            self.tls_srv.server_address[1],
            context=self.client_ctx,
            timeout=5,
        )
        try:
            conn.request("POST", "%s?page=sample.htm" % REPORT_PATH, body=b"PASS [ok]: yes\n")
            resp = conn.getresponse()
            self.assertEqual(resp.status, 204)
            resp.read()
        finally:
            conn.close()

        self.assertEqual(self.tls_srv.get_report("sample.htm"), "PASS [ok]: yes\n")
        # Report POST must not pollute obslog requests.
        snap = self.tls_srv.obslog.snapshot("tok_rep")
        self.assertEqual(len(snap["requests"]), 1)
        self.assertTrue(snap["requests"][0]["path"].startswith("/sample.htm"))

    def test_sidecar_scheme_parsing_and_certdb_seeding(self):
        with tempfile.TemporaryDirectory(prefix="rz_sidecar_") as tmp:
            with open(os.path.join(tmp, "expected-results.json"), "w", encoding="utf-8") as fh:
                json.dump({"smoke_only": [], "min_pass": {}, "known_fail": {}}, fh)
            exp_dir = os.path.join(tmp, "expectations")
            os.makedirs(exp_dir)
            with open(os.path.join(exp_dir, "tls-page.json"), "w", encoding="utf-8") as fh:
                json.dump({"file": "tls-page.htm", "scheme": "https", "min_pass": 2}, fh)

            loaded = rmt.load_expected_results(tmp)
            self.assertEqual(loaded["scheme"].get("tls-page.htm"), "https")

            with open(os.path.join(exp_dir, "bad-scheme.json"), "w", encoding="utf-8") as fh:
                json.dump({"file": "bad.htm", "scheme": "ftp", "min_pass": 1}, fh)
            with self.assertRaises(ValueError):
                rmt.load_expected_results(tmp)

        # Verify seed_profile_certdb copies cert8.db, key3.db, secmod.db into .slt dir.
        with tempfile.TemporaryDirectory(prefix="rz_certseed_") as home:
            def fake_create(h, _disp):
                os.makedirs(os.path.join(h, ".retrozilla", "default", "abcd1234.slt"))

            slt = rmt.seed_profile_certdb(home, create_profile_fn=fake_create)
            for fn in rmt.TLS_NSSDB_FILES:
                self.assertTrue(os.path.isfile(os.path.join(slt, fn)))

    def test_sequential_connections_record_distinct_conn_ids(self):
        # Regression test: sequential closed sockets must not collide via id() reuse.
        total = 10
        for i in range(total):
            conn = http.client.HTTPConnection("127.0.0.1", self.http_srv.server_address[1], timeout=5)
            try:
                conn.request("GET", "%s?token=tok_seq&seq=%d" % (OBS_ECHO_PATH, i))
                resp = conn.getresponse()
                self.assertEqual(resp.status, 200)
                resp.read()
            finally:
                conn.close()

        snap = self.http_srv.obslog.snapshot("tok_seq")
        self.assertEqual(snap["connection_count"], total)
        self.assertEqual(len(snap["connections"]), total)
        self.assertEqual(len(snap["requests"]), total)


if __name__ == "__main__":
    unittest.main()
