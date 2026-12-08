# RetroZilla Test-Only TLS Loopback Fixtures

**WARNING: TEST-ONLY PKI. DO NOT TRUST OUTSIDE THROWAWAY TEST PROFILES.**

The private keys, certificates, and NSS database files in this directory exist
exclusively for local loopback HTTPS tests run by `scripts/run_modern_tests.py`
and `tests/test_rztest_servers.py`. Never install `ca.cert.pem` into any real
browser profile or operating system trust store.

## Files

- `ca.key.pem`, `ca.cert.pem`: Test-only RSA 2048 / SHA-256 self-signed root CA
  (`CN=RetroZilla Test-Only Loopback CA (DO NOT TRUST)`), valid for 3650 days.
- `server.key.pem`, `server.cert.pem`: Test-only RSA 2048 / SHA-256 server
  certificate signed by `ca.cert.pem`, with SAN entries `DNS:localhost` and
  `IP:127.0.0.1`, valid for 3650 days.
- `nssdb/cert8.db`, `nssdb/key3.db`, `nssdb/secmod.db`: RetroZilla NSS legacy
  DBM certificate database containing `ca.cert.pem` trusted for SSL (`C,,`).
  RetroZilla (Gecko 1.8.1 / NSS) reads `cert8.db`, `key3.db`, and `secmod.db`
  from `<profile>/*.slt/`.
- `make_fixtures.sh`: Script that regenerates all files above from scratch.

At gate and test runtime, only Python 3 standard library modules are required
because the generated PEM and NSS DB files are committed to the repository.

## Regenerating Fixtures From Scratch

Regeneration requires `openssl` and a built Linux RetroZilla `dist/bin`
directory (containing `run-mozilla.sh` and `xpcshell`). The script uses
RetroZilla's own NSS library via `xpcshell` (`nsIX509CertDB2.addCertFromBase64`)
to create the legacy DBM database with no changes to product Makefiles.

```bash
# Default build directory (obj-linux-release/dist/bin):
./tests/fixtures/tls/make_fixtures.sh

# Or specify an explicit build bin directory:
RZ_BIN_DIR=/path/to/obj-linux-release/dist/bin ./tests/fixtures/tls/make_fixtures.sh
```
