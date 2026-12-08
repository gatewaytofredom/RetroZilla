"""RetroZilla loopback test server package (Card 242).

Provides the shared plain-HTTP and TLS loopback servers with reporter
injection and per-test server-side observation logging. Python 3 stdlib only.
"""

from __future__ import annotations

from .h2_server import RZH2Server
from .hpack import HpackDecoder, HpackError, encode_headers
from .obslog import DEFAULT_TOKEN, ObservationLog, extract_token
from .proxy import RZAuthProxyServer
from .tls_server import (
    COLLECTOR,
    DEFAULT_ALPN_PROTOCOLS,
    DEFAULT_CERTFILE,
    DEFAULT_KEYFILE,
    OBS_ECHO_PATH,
    OBS_LOG_PATH,
    OBS_LOG_RESET_PATH,
    REPORT_PATH,
    RZHttpServer,
    RZTestRequestHandler,
    RZTlsServer,
    inject,
)

__all__ = [
    "COLLECTOR",
    "DEFAULT_ALPN_PROTOCOLS",
    "DEFAULT_CERTFILE",
    "DEFAULT_KEYFILE",
    "DEFAULT_TOKEN",
    "HpackDecoder",
    "HpackError",
    "OBS_ECHO_PATH",
    "OBS_LOG_PATH",
    "OBS_LOG_RESET_PATH",
    "ObservationLog",
    "REPORT_PATH",
    "RZAuthProxyServer",
    "RZH2Server",
    "RZHttpServer",
    "RZTestRequestHandler",
    "RZTlsServer",
    "encode_headers",
    "extract_token",
    "inject",
]
