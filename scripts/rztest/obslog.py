"""Per-test server-side observation log for RetroZilla loopback servers (Card 242).

Records per-connection metadata (TLS flag, TLS version, negotiated ALPN,
cipher) and per-request metadata (method, path, full header list, body length,
and body SHA-1) scoped by a per-test token so parallel jobs do not see each
other's traffic.

Python 3 standard library only.
"""

from __future__ import annotations

import hashlib
import threading
import urllib.parse

DEFAULT_TOKEN = "default"


def _token_from_query(query):
    """Return the first non-empty 'token' or '__rz_token' query parameter."""
    if not query:
        return None
    params = urllib.parse.parse_qs(query, keep_blank_values=False)
    for key in ("token", "__rz_token"):
        vals = params.get(key)
        if vals and vals[0].strip():
            return vals[0].strip()
    return None


def extract_token(path, headers=None):
    """Resolve the observation-log token for an incoming HTTP request.

    Resolution order:
      1. Query parameter 'token' or '__rz_token' on the request URL.
      2. Request header 'X-RZ-Token'.
      3. Query parameter '__rz_token' or 'token' on the Referer header URL.
      4. Fallback to DEFAULT_TOKEN ('default').
    """
    parts = urllib.parse.urlsplit(path or "")
    tok = _token_from_query(parts.query)
    if tok:
        return tok

    if headers is not None:
        hdr_tok = headers.get("X-RZ-Token")
        if hdr_tok and str(hdr_tok).strip():
            return str(hdr_tok).strip()

        referer = headers.get("Referer")
        if referer:
            ref_parts = urllib.parse.urlsplit(str(referer))
            ref_tok = _token_from_query(ref_parts.query)
            if ref_tok:
                return ref_tok

    return DEFAULT_TOKEN


class ObservationLog:
    """Thread-safe, token-scoped store of observed connections and requests."""

    def __init__(self):
        self._lock = threading.Lock()
        self._buckets = {}

    def _bucket(self, token):
        tok = token or DEFAULT_TOKEN
        b = self._buckets.get(tok)
        if b is None:
            b = {"seen_conns": set(), "connections": [], "requests": []}
            self._buckets[tok] = b
        return tok, b

    def record_connection(
        self,
        token,
        conn_id,
        tls=False,
        tls_version=None,
        alpn=None,
        cipher=None,
    ):
        """Record a connection once per (token, conn_id)."""
        with self._lock:
            _, b = self._bucket(token)
            if conn_id in b["seen_conns"]:
                return
            b["seen_conns"].add(conn_id)
            b["connections"].append(
                {
                    "tls": bool(tls),
                    "tls_version": tls_version,
                    "alpn": alpn,
                    "cipher": cipher,
                }
            )

    def record_request(self, token, method, path, headers, body_bytes=b""):
        """Record a single HTTP request with full headers and body SHA-1."""
        raw = body_bytes if isinstance(body_bytes, (bytes, bytearray)) else bytes(body_bytes or b"")
        sha1_hex = hashlib.sha1(raw).hexdigest()
        header_list = [[str(k), str(v)] for k, v in (headers or ())]
        with self._lock:
            _, b = self._bucket(token)
            b["requests"].append(
                {
                    "method": str(method),
                    "path": str(path),
                    "headers": header_list,
                    "body_length": len(raw),
                    "body_sha1": sha1_hex,
                }
            )

    def snapshot(self, token=None):
        """Return a JSON-serializable snapshot for token."""
        tok = token or DEFAULT_TOKEN
        with self._lock:
            b = self._buckets.get(tok)
            if b is None:
                return {
                    "token": tok,
                    "connection_count": 0,
                    "connections": [],
                    "requests": [],
                }
            conns = [dict(c) for c in b["connections"]]
            reqs = [
                {
                    "method": r["method"],
                    "path": r["path"],
                    "headers": [list(h) for h in r["headers"]],
                    "body_length": r["body_length"],
                    "body_sha1": r["body_sha1"],
                }
                for r in b["requests"]
            ]
            return {
                "token": tok,
                "connection_count": len(conns),
                "connections": conns,
                "requests": reqs,
            }

    def reset(self, token=None):
        """Clear observation entries for token, or for all tokens if None."""
        with self._lock:
            if token is None:
                self._buckets.clear()
            else:
                self._buckets.pop(token or DEFAULT_TOKEN, None)
