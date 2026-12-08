# `netwerk/protocol/http/src/` Module Map (Necko HTTP & TLS Integration)

Strict VC6-safe C++98, 2-space indent. `nsHttpConnection` and `nsHttpConnectionMgr` live on the single socket transport thread; do not access them from the main thread without posting an event.

## Core Files & Entry Symbols
- `nsHttpChannel.{h,cpp}` (~4.8K LOC): Main-thread `nsIHttpChannel` request lifecycle, redirects, cache integration, headers, content decoding.
- `nsHttpHandler.{h,cpp}` (~1.8K LOC): Protocol handler singleton, HTTP prefs (`network.http.max-persistent-connections-per-server`, keep-alive, User-Agent, connection manager ownership).
- `nsHttpConnectionMgr.{h,cpp}` (~1.1K LOC): Per-origin connection pools, pending transaction queues, `max-start-delay` stall recovery, keep-alive pruning.
- `nsHttpConnection.{h,cpp}` (~815 LOC): Single TCP/TLS socket wrapper driving `nsAHttpTransaction` via `nsAHttpSegmentReader` / `nsAHttpSegmentWriter`. Primary integration seam for ALPN / HTTP/2 multiplexing (Card 203).
- `nsHttpTransaction.{h,cpp}` (~1.1K LOC): HTTP request serialization and response stream state machine.
- `nsHttpPipeline.cpp` (~590 LOC): Reference `nsAHttpTransaction` multi-request adapter on `nsHttpConnection`.
- `nsHttp2Frame.{h,cpp}` (~580 LOC): RFC 9113 9-byte binary frame parser/serializer.
- `nsHttp2Hpack.{h,cpp}` (~660 LOC): RFC 7541 static table, Huffman decoder, literal-without-indexing encoder.
- `nsHttp2Stream.{h,cpp}` (~260 LOC): Per-stream `nsAHttpSegmentReader` / `nsAHttpSegmentWriter` adapter for `nsAHttpTransaction`.
- `nsHttp2Session.{h,cpp}` (~930 LOC): HTTP/2 multiplexer (`nsAHttpTransaction` + `nsAHttpConnection`) with flow control and retry fallback.
- `nsHttpResponseHead.cpp`, `nsHttpHeaderArray.cpp`, `nsHttpChunkedDecoder.cpp`: Response header parsing and chunked transfer decoding.

## Neighboring TLS & Cache Integration Points
- `security/manager/ssl/src/nsNSSComponent.cpp`: NSS 3.42 init, TLS version range, cipher prefs, session tickets, `nssckbi` root module loading.
- `security/manager/ssl/src/nsNSSIOLayer.cpp`: Per-socket SSL/TLS layer (`SSL_OptionSet`, ALPN `SSL_SetNextProtoNego`).
- `netwerk/cache/src/nsCacheService.cpp`: Memory/disk cache budgets (`memory.low_ram_mode`).
- `netwerk/system/win32/nsNotifyAddrListener.cpp`: Dynamic `iphlpapi.dll` network-change listener (must stay Win95-safe via `GetProcAddress`).

## Coupled Files (Must Update Together)
- **New `.cpp` file:** Add to `netwerk/protocol/http/src/Makefile.in` (`CPPSRCS`).
- **New HTTP pref:** Add default in `modules/libpref/src/init/all.js` and read in `nsHttpHandler::PrefsChanged`.

## Fast Incremental Build & Test Commands
```bash
# Incremental compile (Linux)
make -C obj-linux-release/netwerk/protocol/http/src && make -C obj-linux-release/netwerk/build

# Targeted networking browser tests
python3 scripts/run_modern_tests.py --only rz-net-
```
