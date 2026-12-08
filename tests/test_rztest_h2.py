"""Unit tests for RetroZilla HPACK, scriptable H2 server, and auth proxy (Card 243).

Covers:
  - RFC 7541 Appendix C.2, C.3, C.4, C.5, C.6 HPACK decoding (raw & Huffman)
  - Every adversarial H2 scenario in scripts/rztest/h2_server.py
  - ALPN http/1.1 fallback on RZH2Server
  - RZAuthProxyServer CONNECT tunneling, 407 challenge, and origin header logging

Python 3 standard library only.
"""

from __future__ import annotations

import base64
import hashlib
import http.client
import json
import os
import socket
import ssl
import struct
import sys
import tempfile
import threading
import unittest

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCRIPTS_DIR = os.path.join(REPO_ROOT, "scripts")
if SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, SCRIPTS_DIR)

from rztest.h2_server import (
    CLIENT_PREFACE,
    ERROR_CODES,
    FLAG_ACK,
    FLAG_END_HEADERS,
    FLAG_END_STREAM,
    FRAME_CONTINUATION,
    FRAME_DATA,
    FRAME_GOAWAY,
    FRAME_HEADERS,
    FRAME_RST_STREAM,
    FRAME_SETTINGS,
    FRAME_WINDOW_UPDATE,
    RZH2Server,
    SETTINGS_MAX_CONCURRENT_STREAMS,
    SETTINGS_MAX_FRAME_SIZE,
    pack_frame,
    pack_settings,
    read_frame,
)
from rztest.hpack import HpackDecoder, HpackError, encode_headers, huffman_decode
from rztest.proxy import RZAuthProxyServer
from rztest.tls_server import DEFAULT_FIXTURES_DIR

CA_CERT = os.path.join(DEFAULT_FIXTURES_DIR, "ca.cert.pem")


def _hex(s: str) -> bytes:
    return bytes.fromhex("".join(s.split()))


def _client_ssl_ctx(alpn):
    ctx = ssl.create_default_context(cafile=CA_CERT)
    if alpn:
        ctx.set_alpn_protocols(list(alpn))
    return ctx


class MinimalH2Client:
    """Minimal stdlib HTTP/2 client for testing RZH2Server scenarios."""

    def __init__(self, host: str, port: int, alpn=("h2",)):
        raw = socket.create_connection((host, port), timeout=10.0)
        ctx = _client_ssl_ctx(alpn)
        self.sock = ctx.wrap_socket(raw, server_hostname="127.0.0.1")
        self.sock.settimeout(10.0)
        self.decoder = HpackDecoder()
        self.server_settings = {}
        self.next_sid = 1

        self.sock.sendall(CLIENT_PREFACE + pack_settings([]))
        # Read server initial SETTINGS and ACK it; also consume ACK to ours.
        got_server_settings = False
        got_ack = False
        while not (got_server_settings and got_ack):
            frame = read_frame(self.sock)
            assert frame is not None, "EOF during H2 handshake"
            ftype, flags, sid, payload = frame
            if ftype == FRAME_SETTINGS:
                if flags & FLAG_ACK:
                    got_ack = True
                else:
                    for off in range(0, len(payload), 6):
                        k, v = struct.unpack("!HI", payload[off:off + 6])
                        self.server_settings[k] = v
                    self.sock.sendall(pack_settings([], ack=True))
                    got_server_settings = True

    def send_request(self, method: str, path: str, headers=None, body: bytes = b""):
        sid = self.next_sid
        self.next_sid += 2
        hdrs = [
            (":method", method),
            (":scheme", "https"),
            (":authority", "127.0.0.1"),
            (":path", path),
        ]
        if headers:
            hdrs.extend(headers)
        block = encode_headers(hdrs)
        flags = FLAG_END_HEADERS | (FLAG_END_STREAM if not body else 0)
        self.sock.sendall(pack_frame(FRAME_HEADERS, flags, sid, block))
        if body:
            self.sock.sendall(pack_frame(FRAME_DATA, FLAG_END_STREAM, sid, body))
        return sid

    def read_until_stream_end(self, target_sid: int, auto_window_update: bool = True):
        frames = []
        headers_blocks = []
        cur_block = None
        body = bytearray()
        rst_code = None
        goaway = None
        eof = False

        while True:
            frame = read_frame(self.sock)
            if frame is None:
                eof = True
                break
            ftype, flags, sid, payload = frame
            frames.append(frame)

            if ftype == FRAME_SETTINGS and not (flags & FLAG_ACK):
                self.sock.sendall(pack_settings([], ack=True))
                continue
            if ftype == FRAME_GOAWAY:
                last_sid, err = struct.unpack("!II", payload[:8])
                goaway = (last_sid & 0x7FFFFFFF, err)
                break
            if sid != target_sid:
                continue
            if ftype == FRAME_RST_STREAM:
                rst_code = struct.unpack("!I", payload[:4])[0]
                break
            if ftype == FRAME_HEADERS:
                cur_block = bytearray(payload)
                if flags & FLAG_END_HEADERS:
                    headers_blocks.append(self.decoder.decode(bytes(cur_block)))
                    cur_block = None
                if flags & FLAG_END_STREAM:
                    break
            elif ftype == FRAME_CONTINUATION:
                cur_block.extend(payload)
                if flags & FLAG_END_HEADERS:
                    headers_blocks.append(self.decoder.decode(bytes(cur_block)))
                    cur_block = None
            elif ftype == FRAME_DATA:
                body.extend(payload)
                if auto_window_update and len(payload) > 0:
                    wu = struct.pack("!I", len(payload) & 0x7FFFFFFF)
                    try:
                        self.sock.sendall(pack_frame(FRAME_WINDOW_UPDATE, 0, 0, wu))
                        self.sock.sendall(pack_frame(FRAME_WINDOW_UPDATE, 0, sid, wu))
                    except (OSError, ssl.SSLError):
                        pass
                if flags & FLAG_END_STREAM:
                    break

        return {
            "frames": frames,
            "headers_blocks": headers_blocks,
            "body": bytes(body),
            "rst_code": rst_code,
            "goaway": goaway,
            "eof": eof,
        }

    def close(self):
        try:
            self.sock.close()
        except OSError:
            pass


class HpackRfc7541Tests(unittest.TestCase):
    """RFC 7541 Appendix C test vectors."""

    def test_c2_header_field_examples(self):
        # C.2.1 Literal Header Field with Indexing
        d = HpackDecoder()
        hdrs = d.decode(_hex("400a 6375 7374 6f6d 2d6b 6579 0d63 7573 746f 6d2d 6865 6164 6572"))
        self.assertEqual(hdrs, [("custom-key", "custom-header")])
        self.assertEqual(d.dynamic_table, [("custom-key", "custom-header")])
        self.assertEqual(d.dynamic_size, 55)

        # C.2.2 Literal Header Field without Indexing
        d2 = HpackDecoder()
        hdrs2 = d2.decode(_hex("040c 2f73 616d 706c 652f 7061 7468"))
        self.assertEqual(hdrs2, [(":path", "/sample/path")])
        self.assertEqual(d2.dynamic_table, [])

        # C.2.3 Literal Header Field Never Indexed
        d3 = HpackDecoder()
        hdrs3 = d3.decode(_hex("1008 7061 7373 776f 7264 0673 6563 7265 74"))
        self.assertEqual(hdrs3, [("password", "secret")])
        self.assertEqual(d3.dynamic_table, [])

        # C.2.4 Indexed Header Field
        d4 = HpackDecoder()
        self.assertEqual(d4.decode(_hex("82")), [(":method", "GET")])

    def test_c3_requests_without_huffman(self):
        d = HpackDecoder()
        # C.3.1 First Request
        self.assertEqual(
            d.decode(_hex("8286 8441 0f77 7777 2e65 7861 6d70 6c65 2e63 6f6d")),
            [(":method", "GET"), (":scheme", "http"), (":path", "/"), (":authority", "www.example.com")],
        )
        self.assertEqual(d.dynamic_size, 57)

        # C.3.2 Second Request
        self.assertEqual(
            d.decode(_hex("8286 84be 5808 6e6f 2d63 6163 6865")),
            [
                (":method", "GET"), (":scheme", "http"), (":path", "/"),
                (":authority", "www.example.com"), ("cache-control", "no-cache"),
            ],
        )
        self.assertEqual(d.dynamic_size, 110)

        # C.3.3 Third Request
        self.assertEqual(
            d.decode(_hex("8287 85bf 400a 6375 7374 6f6d 2d6b 6579 0c63 7573 746f 6d2d 7661 6c75 65")),
            [
                (":method", "GET"), (":scheme", "https"), (":path", "/index.html"),
                (":authority", "www.example.com"), ("custom-key", "custom-value"),
            ],
        )
        self.assertEqual(d.dynamic_size, 164)

    def test_c4_requests_with_huffman(self):
        d = HpackDecoder()
        # C.4.1 First Request
        self.assertEqual(
            d.decode(_hex("8286 8441 8cf1 e3c2 e5f2 3a6b a0ab 90f4 ff")),
            [(":method", "GET"), (":scheme", "http"), (":path", "/"), (":authority", "www.example.com")],
        )
        # C.4.2 Second Request
        self.assertEqual(
            d.decode(_hex("8286 84be 5886 a8eb 1064 9cbf")),
            [
                (":method", "GET"), (":scheme", "http"), (":path", "/"),
                (":authority", "www.example.com"), ("cache-control", "no-cache"),
            ],
        )
        # C.4.3 Third Request
        self.assertEqual(
            d.decode(_hex("8287 85bf 4088 25a8 49e9 5ba9 7d7f 8925 a849 e95b b8e8 b4bf")),
            [
                (":method", "GET"), (":scheme", "https"), (":path", "/index.html"),
                (":authority", "www.example.com"), ("custom-key", "custom-value"),
            ],
        )
        self.assertEqual(d.dynamic_size, 164)

    def test_c5_responses_without_huffman_and_eviction(self):
        d = HpackDecoder(max_table_size=256)
        # C.5.1 First Response
        r1 = d.decode(_hex(
            "4803 3330 3258 0770 7269 7661 7465 611d"
            "4d6f 6e2c 2032 3120 4f63 7420 3230 3133"
            "2032 303a 3133 3a32 3120 474d 546e 1768"
            "7474 7073 3a2f 2f77 7777 2e65 7861 6d70"
            "6c65 2e63 6f6d"
        ))
        self.assertEqual(r1, [
            (":status", "302"),
            ("cache-control", "private"),
            ("date", "Mon, 21 Oct 2013 20:13:21 GMT"),
            ("location", "https://www.example.com"),
        ])
        self.assertEqual(d.dynamic_size, 222)

        # C.5.2 Second Response (evicts :status 302)
        r2 = d.decode(_hex("4803 3330 37c1 c0bf"))
        self.assertEqual(r2, [
            (":status", "307"),
            ("cache-control", "private"),
            ("date", "Mon, 21 Oct 2013 20:13:21 GMT"),
            ("location", "https://www.example.com"),
        ])
        self.assertEqual(d.dynamic_size, 222)

        # C.5.3 Third Response
        r3 = d.decode(_hex(
            "88c1 611d 4d6f 6e2c 2032 3120 4f63 7420"
            "3230 3133 2032 303a 3133 3a32 3220 474d"
            "54c0 5a04 677a 6970 7738 666f 6f3d 4153"
            "444a 4b48 514b 425a 584f 5157 454f 5049"
            "5541 5851 5745 4f49 553b 206d 6178 2d61"
            "6765 3d33 3630 303b 2076 6572 7369 6f6e"
            "3d31"
        ))
        self.assertEqual(r3, [
            (":status", "200"),
            ("cache-control", "private"),
            ("date", "Mon, 21 Oct 2013 20:13:22 GMT"),
            ("location", "https://www.example.com"),
            ("content-encoding", "gzip"),
            ("set-cookie", "foo=ASDJKHQKBZXOQWEOPIUAXQWEOIU; max-age=3600; version=1"),
        ])
        self.assertEqual(d.dynamic_size, 215)

    def test_c6_responses_with_huffman(self):
        d = HpackDecoder(max_table_size=256)
        # C.6.1 First Response
        r1 = d.decode(_hex(
            "4882 6402 5885 aec3 771a 4b61 96d0 7abe"
            "9410 54d4 44a8 2005 9504 0b81 66e0 82a6"
            "2d1b ff6e 919d 29ad 1718 63c7 8f0b 97c8"
            "e9ae 82ae 43d3"
        ))
        self.assertEqual(r1, [
            (":status", "302"),
            ("cache-control", "private"),
            ("date", "Mon, 21 Oct 2013 20:13:21 GMT"),
            ("location", "https://www.example.com"),
        ])
        # C.6.2 Second Response
        r2 = d.decode(_hex("4883 640e ffc1 c0bf"))
        self.assertEqual(r2, [
            (":status", "307"),
            ("cache-control", "private"),
            ("date", "Mon, 21 Oct 2013 20:13:21 GMT"),
            ("location", "https://www.example.com"),
        ])
        # C.6.3 Third Response
        r3 = d.decode(_hex(
            "88c1 6196 d07a be94 1054 d444 a820 0595"
            "040b 8166 e084 a62d 1bff c05a 839b d9ab"
            "77ad 94e7 821d d7f2 e6c7 b335 dfdf cd5b"
            "3960 d5af 2708 7f36 72c1 ab27 0fb5 291f"
            "9587 3160 65c0 03ed 4ee5 b106 3d50 07"
        ))
        self.assertEqual(r3, [
            (":status", "200"),
            ("cache-control", "private"),
            ("date", "Mon, 21 Oct 2013 20:13:22 GMT"),
            ("location", "https://www.example.com"),
            ("content-encoding", "gzip"),
            ("set-cookie", "foo=ASDJKHQKBZXOQWEOPIUAXQWEOIU; max-age=3600; version=1"),
        ])
        self.assertEqual(d.dynamic_size, 215)

    def test_encode_roundtrip_and_invalid_huffman(self):
        pairs = [(":status", "200"), ("content-type", "text/plain"), ("x-test", "ok")]
        self.assertEqual(HpackDecoder().decode(encode_headers(pairs)), pairs)
        # Non-EOS padding (0 bits instead of 1s) must raise HpackError.
        with self.assertRaises(HpackError):
            huffman_decode(b"\x00")


class H2ServerScenariosTests(unittest.TestCase):
    """Drive every scenario in RZH2Server and verify wire frames + obslog."""

    def setUp(self):
        self.tmpdir = tempfile.TemporaryDirectory(prefix="rz_h2test_")
        with open(os.path.join(self.tmpdir.name, "sample.htm"), "w", encoding="utf-8") as fh:
            fh.write("<!DOCTYPE html><html><head></head><body><div id='out'>ok</div></body></html>")

    def tearDown(self):
        self.tmpdir.cleanup()

    def _start_server(self, default_scenario=None):
        srv = RZH2Server(directory=self.tmpdir.name, default_scenario=default_scenario)
        t = threading.Thread(target=srv.serve_forever, daemon=True)
        t.start()
        return srv

    def _stop_server(self, srv):
        srv.shutdown()
        srv.server_close()

    def test_normal_and_alpn_http11_fallback(self):
        srv = self._start_server()
        try:
            port = srv.server_address[1]
            # 1. H2 request + obslog check
            c = MinimalH2Client("127.0.0.1", port, alpn=("h2", "http/1.1"))
            try:
                sid = c.send_request("GET", "/__rz/h2/normal/ping?token=t_norm", headers=[("x-rz-hi", "1")])
                res = c.read_until_stream_end(sid)
                self.assertEqual(dict(res["headers_blocks"][0])[":status"], "200")
                self.assertTrue(json.loads(res["body"].decode("utf-8"))["ok"])

                sid_log = c.send_request("GET", "/__rz/log?token=t_norm")
                log_res = c.read_until_stream_end(sid_log)
                snap = json.loads(log_res["body"].decode("utf-8"))
                self.assertEqual(snap["connection_count"], 1)
                self.assertEqual(snap["connections"][0]["alpn"], "h2")
                self.assertEqual(snap["requests"][0]["stream_id"], sid)
                self.assertTrue(snap["requests"][0]["end_stream_on_headers"])
            finally:
                c.close()

            # 2. HTTP/1.1 fallback when client only offers http/1.1
            conn = http.client.HTTPSConnection("127.0.0.1", port, context=_client_ssl_ctx(("http/1.1",)))
            try:
                conn.request("GET", "/__rz/echo?token=t_h1")
                r = conn.getresponse()
                self.assertEqual(r.status, 200)
                r.read()
                conn.request("GET", "/__rz/log?token=t_h1")
                r2 = conn.getresponse()
                snap_h1 = json.loads(r2.read().decode("utf-8"))
                self.assertEqual(snap_h1["connections"][0]["alpn"], "http/1.1")
            finally:
                conn.close()
        finally:
            self._stop_server(srv)

    def test_max_streams_and_huge_max_frame_size(self):
        srv1 = self._start_server(default_scenario="max-streams=3")
        try:
            c = MinimalH2Client("127.0.0.1", srv1.server_address[1])
            try:
                self.assertEqual(c.server_settings.get(SETTINGS_MAX_CONCURRENT_STREAMS), 3)
            finally:
                c.close()
        finally:
            self._stop_server(srv1)

        srv2 = self._start_server(default_scenario="huge-max-frame-size")
        try:
            c = MinimalH2Client("127.0.0.1", srv2.server_address[1])
            try:
                self.assertEqual(c.server_settings.get(SETTINGS_MAX_FRAME_SIZE), 16777215)
                sid = c.send_request("GET", "/__rz/h2/huge-max-frame-size?token=t_huge")
                res = c.read_until_stream_end(sid)
                self.assertEqual(len(res["body"]), 1024 * 1024)
                data_frames = [f for f in res["frames"] if f[0] == FRAME_DATA and f[2] == sid]
                self.assertEqual(len(data_frames), 1)
                self.assertEqual(len(data_frames[0][3]), 1024 * 1024)
            finally:
                c.close()
        finally:
            self._stop_server(srv2)

    def test_rst_after_body_and_goaway(self):
        srv = self._start_server()
        try:
            c = MinimalH2Client("127.0.0.1", srv.server_address[1])
            try:
                payload = b"important-post-body"
                sid1 = c.send_request("POST", "/__rz/h2/rst-after-body=INTERNAL_ERROR?token=t_rst", body=payload)
                r1 = c.read_until_stream_end(sid1)
                self.assertEqual(r1["rst_code"], ERROR_CODES["INTERNAL_ERROR"])

                sid2 = c.send_request("POST", "/__rz/h2/rst-after-body=REFUSED_STREAM?token=t_rst", body=payload)
                r2 = c.read_until_stream_end(sid2)
                self.assertEqual(r2["rst_code"], ERROR_CODES["REFUSED_STREAM"])

                snap = srv.obslog.snapshot("t_rst")
                self.assertEqual(len(snap["requests"]), 2)
                self.assertEqual(snap["requests"][0]["body_sha1"], hashlib.sha1(payload).hexdigest())
                self.assertFalse(snap["requests"][0]["end_stream_on_headers"])

                sid3 = c.send_request("GET", "/__rz/h2/goaway=3?token=t_rst")
                r3 = c.read_until_stream_end(sid3)
                self.assertEqual(r3["goaway"], (3, ERROR_CODES["NO_ERROR"]))
            finally:
                c.close()
        finally:
            self._stop_server(srv)

    def test_drop_socket_trailers_no_status_continuation_flood_slow_window_basic_auth(self):
        srv = self._start_server()
        try:
            port = srv.server_address[1]

            # drop-socket-mid-response
            c = MinimalH2Client("127.0.0.1", port)
            try:
                sid = c.send_request("GET", "/__rz/h2/drop-socket-mid-response?token=t_drop")
                r = c.read_until_stream_end(sid)
                self.assertTrue(r["eof"])
                self.assertIsNone(r["goaway"])
                self.assertEqual(r["body"], b"partial-body-before-drop")
            finally:
                c.close()

            # trailers, no-status, continuation-flood, basic-auth, slow-window
            c2 = MinimalH2Client("127.0.0.1", port)
            try:
                # trailers
                sid = c2.send_request("GET", "/__rz/h2/trailers?token=t_misc")
                rt = c2.read_until_stream_end(sid)
                self.assertEqual(len(rt["headers_blocks"]), 2)
                self.assertNotIn("content-length", dict(rt["headers_blocks"][0]))
                self.assertEqual(dict(rt["headers_blocks"][1]).get("x-rz-trailer"), "trailer-ok")
                self.assertEqual(rt["body"], b"trailers-body-ok")

                # no-status
                sid = c2.send_request("GET", "/__rz/h2/no-status?token=t_misc")
                rn = c2.read_until_stream_end(sid)
                self.assertNotIn(":status", dict(rn["headers_blocks"][0]))

                # continuation-flood=6
                sid = c2.send_request("GET", "/__rz/h2/continuation-flood=6?token=t_misc")
                rc = c2.read_until_stream_end(sid)
                cont_frames = [f for f in rc["frames"] if f[0] == FRAME_CONTINUATION and f[2] == sid]
                self.assertEqual(len(cont_frames), 6)
                self.assertEqual(rc["body"], b"continuation-ok")

                # basic-auth (401 then 200)
                sid = c2.send_request("GET", "/__rz/h2/basic-auth?token=t_auth")
                ra1 = c2.read_until_stream_end(sid)
                self.assertEqual(dict(ra1["headers_blocks"][0])[":status"], "401")

                cred = "Basic " + base64.b64encode(b"rzuser:rzpass").decode("ascii")
                sid = c2.send_request("GET", "/__rz/h2/basic-auth?token=t_auth", headers=[("authorization", cred)])
                ra2 = c2.read_until_stream_end(sid)
                self.assertEqual(dict(ra2["headers_blocks"][0])[":status"], "200")
                self.assertEqual(ra2["body"], b"auth-ok")
                self.assertEqual(len(srv.obslog.snapshot("t_auth")["requests"]), 2)

                # slow-window=131072 (exceeds 65535 initial window; requires WINDOW_UPDATE)
                sid = c2.send_request("GET", "/__rz/h2/slow-window=131072?token=t_win")
                rw = c2.read_until_stream_end(sid, auto_window_update=True)
                self.assertEqual(len(rw["body"]), 131072)
                snap_win = srv.obslog.snapshot("t_win")
                self.assertGreater(snap_win["connections"][0]["window_update_total"], 0)
            finally:
                c2.close()
        finally:
            self._stop_server(srv)


class AuthProxyTests(unittest.TestCase):
    """Verify RZAuthProxyServer CONNECT, 407 challenge, and origin header logging."""

    def test_connect_407_and_tunnel_to_origin(self):
        with tempfile.TemporaryDirectory(prefix="rz_proxytest_") as tmpdir:
            origin = RZH2Server(directory=tmpdir)
            threading.Thread(target=origin.serve_forever, daemon=True).start()
            proxy = RZAuthProxyServer(auth_creds=("puser", "ppass"))
            threading.Thread(target=proxy.serve_forever, daemon=True).start()
            try:
                oport = origin.server_address[1]
                pport = proxy.server_address[1]

                # 1. CONNECT without credentials -> 407
                s1 = socket.create_connection(("127.0.0.1", pport), timeout=5.0)
                try:
                    s1.sendall(("CONNECT 127.0.0.1:%d HTTP/1.1\r\nHost: 127.0.0.1:%d\r\n\r\n" % (oport, oport)).encode("ascii"))
                    resp = s1.recv(4096).decode("latin1")
                    self.assertIn("407 Proxy Authentication Required", resp)
                    self.assertIn("Proxy-Authenticate: Basic", resp)
                finally:
                    s1.close()

                # 2. CONNECT with valid credentials -> 200 + TLS request to origin
                auth = "Basic " + base64.b64encode(b"puser:ppass").decode("ascii")
                s2 = socket.create_connection(("127.0.0.1", pport), timeout=5.0)
                try:
                    s2.sendall((
                        "CONNECT 127.0.0.1:%d HTTP/1.1\r\n"
                        "Host: 127.0.0.1:%d\r\n"
                        "Proxy-Authorization: %s\r\n\r\n" % (oport, oport, auth)
                    ).encode("ascii"))
                    resp2 = s2.recv(4096).decode("latin1")
                    self.assertIn("200 Connection Established", resp2)

                    tls_sock = _client_ssl_ctx(("http/1.1",)).wrap_socket(s2, server_hostname="127.0.0.1")
                    try:
                        tls_sock.sendall(
                            b"GET /__rz/echo?token=t_proxy HTTP/1.1\r\n"
                            b"Host: 127.0.0.1\r\n"
                            b"X-Origin-Check: arrived\r\n"
                            b"Connection: close\r\n\r\n"
                        )
                        body = b""
                        while True:
                            chunk = tls_sock.recv(4096)
                            if not chunk:
                                break
                            body += chunk
                        self.assertIn(b"200 OK", body)
                    finally:
                        tls_sock.close()
                finally:
                    s2.close()

                events = proxy.events()
                self.assertEqual([e["status"] for e in events], [407, 200])
                snap = origin.obslog.snapshot("t_proxy")
                self.assertEqual(len(snap["requests"]), 1)
                hdr_map = {k.lower(): v for k, v in snap["requests"][0]["headers"]}
                self.assertEqual(hdr_map.get("x-origin-check"), "arrived")
                self.assertNotIn("proxy-authorization", hdr_map)
            finally:
                proxy.shutdown()
                proxy.server_close()
                origin.shutdown()
                origin.server_close()


if __name__ == "__main__":
    unittest.main()
