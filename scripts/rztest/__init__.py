"""RetroZilla loopback test server package (Card 242).

Provides the shared plain-HTTP and TLS loopback servers with reporter
injection and per-test server-side observation logging. Python 3 stdlib only.
"""

from __future__ import annotations

from .obslog import DEFAULT_TOKEN, ObservationLog, extract_token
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
    "OBS_ECHO_PATH",
    "OBS_LOG_PATH",
    "OBS_LOG_RESET_PATH",
    "ObservationLog",
    "REPORT_PATH",
    "RZHttpServer",
    "RZTestRequestHandler",
    "RZTlsServer",
    "extract_token",
    "inject",
]
