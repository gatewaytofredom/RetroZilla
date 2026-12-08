#!/usr/bin/env bash
# Regenerate all TEST-ONLY TLS PKI fixtures and NSS cert DB files from scratch.
#
# WARNING: These keys and certificates are strictly for local loopback testing
# in throwaway RetroZilla profiles. NEVER trust ca.cert.pem in any real browser
# or operating system trust store.
#
# Requirements (for regeneration only; committed outputs need only Python stdlib):
#   - openssl
#   - RetroZilla build bin dir containing run-mozilla.sh + xpcshell
#     (set RZ_BIN_DIR, or default to <repo>/obj-linux-release/dist/bin)

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../../.." && pwd)"
BIN_DIR="${RZ_BIN_DIR:-${REPO_ROOT}/obj-linux-release/dist/bin}"
NSSDB_DIR="${SCRIPT_DIR}/nssdb"

if ! command -v openssl >/dev/null 2>&1; then
  echo "ERROR: openssl is required to regenerate TLS fixtures." >&2
  exit 1
fi

if [ ! -x "${BIN_DIR}/run-mozilla.sh" ] || [ ! -x "${BIN_DIR}/xpcshell" ]; then
  echo "ERROR: RetroZilla xpcshell not found in ${BIN_DIR}." >&2
  echo "Build Linux RetroZilla first or set RZ_BIN_DIR=/path/to/dist/bin." >&2
  exit 1
fi

TMP_DIR="$(mktemp -d -t rz_tls_fixtures_XXXXXX)"
cleanup() {
  rm -rf "${TMP_DIR}"
}
trap cleanup EXIT

# Remove old generated artifacts so regeneration is strictly from scratch.
rm -f "${SCRIPT_DIR}/ca.key.pem" \
      "${SCRIPT_DIR}/ca.cert.pem" \
      "${SCRIPT_DIR}/server.key.pem" \
      "${SCRIPT_DIR}/server.cert.pem"
rm -rf "${NSSDB_DIR}"
mkdir -p "${NSSDB_DIR}"

# 1. Generate TEST-ONLY CA key and self-signed X.509 v3 root certificate.
# Validity is 3650 days (10 years), staying safely below 32-bit time_t Y2038.
openssl req -x509 -newkey rsa:2048 -nodes \
  -keyout "${SCRIPT_DIR}/ca.key.pem" \
  -out "${SCRIPT_DIR}/ca.cert.pem" \
  -days 3650 -sha256 \
  -subj "/O=RetroZilla Test-Only PKI/CN=RetroZilla Test-Only Loopback CA (DO NOT TRUST)" \
  -addext "basicConstraints=critical,CA:TRUE" \
  -addext "keyUsage=critical,keyCertSign,cRLSign" \
  -addext "subjectKeyIdentifier=hash" \
  2>/dev/null

# 2. Generate TEST-ONLY server key and CSR for localhost / 127.0.0.1.
openssl req -newkey rsa:2048 -nodes \
  -keyout "${SCRIPT_DIR}/server.key.pem" \
  -out "${TMP_DIR}/server.csr.pem" \
  -subj "/O=RetroZilla Test-Only PKI/CN=localhost" \
  2>/dev/null

cat > "${TMP_DIR}/server.ext" <<'EOF'
basicConstraints=critical,CA:FALSE
keyUsage=critical,digitalSignature,keyEncipherment
extendedKeyUsage=serverAuth
subjectAltName=DNS:localhost,IP:127.0.0.1
subjectKeyIdentifier=hash
authorityKeyIdentifier=keyid,issuer
EOF

openssl x509 -req \
  -in "${TMP_DIR}/server.csr.pem" \
  -CA "${SCRIPT_DIR}/ca.cert.pem" \
  -CAkey "${SCRIPT_DIR}/ca.key.pem" \
  -CAcreateserial \
  -CAserial "${TMP_DIR}/ca.srl" \
  -out "${SCRIPT_DIR}/server.cert.pem" \
  -days 3650 -sha256 \
  -extfile "${TMP_DIR}/server.ext" \
  2>/dev/null

# Verify the generated server cert chains cleanly to the test CA.
openssl verify -CAfile "${SCRIPT_DIR}/ca.cert.pem" "${SCRIPT_DIR}/server.cert.pem" >/dev/null

# 3. Build RetroZilla NSS legacy DBM cert DB (cert8.db, key3.db, secmod.db)
# with ca.cert.pem imported and trusted for SSL ("C,,") using RetroZilla's own
# NSS via xpcshell nsIX509CertDB2.addCertFromBase64.
CA_B64="$(grep -v '^-----' "${SCRIPT_DIR}/ca.cert.pem" | tr -d '\r\n')"

cat > "${TMP_DIR}/import_ca.js" <<EOF
const Cc = Components.classes;
const Ci = Components.interfaces;
var profFile = Cc["@mozilla.org/file/local;1"].createInstance(Ci.nsILocalFile);
profFile.initWithPath("${NSSDB_DIR}");
var provider = {
  getFile: function(prop, persistent) {
    if (prop == "ProfD" || prop == "ProfLD" || prop == "ProfDS") {
      persistent.value = true;
      return profFile.clone();
    }
    throw Components.results.NS_ERROR_FAILURE;
  },
  QueryInterface: function(iid) {
    if (iid.equals(Ci.nsIDirectoryServiceProvider) || iid.equals(Ci.nsISupports)) {
      return this;
    }
    throw Components.results.NS_ERROR_NO_INTERFACE;
  }
};
var ds = Cc["@mozilla.org/file/directory_service;1"].getService(Ci.nsIDirectoryService);
ds.registerProvider(provider);
var certdb = Cc["@mozilla.org/security/x509certdb;1"].getService(Ci.nsIX509CertDB2);
certdb.addCertFromBase64("${CA_B64}", "C,,", "RetroZilla Test-Only Loopback CA");
print("NSS_CA_IMPORT_OK");
EOF

"${BIN_DIR}/run-mozilla.sh" "${BIN_DIR}/xpcshell" "${TMP_DIR}/import_ca.js"

for dbfile in cert8.db key3.db secmod.db; do
  if [ ! -f "${NSSDB_DIR}/${dbfile}" ]; then
    echo "ERROR: expected NSS DB file missing: ${NSSDB_DIR}/${dbfile}" >&2
    exit 1
  fi
done

echo "Generated TEST-ONLY TLS fixtures in ${SCRIPT_DIR}:"
ls -la "${SCRIPT_DIR}/ca.key.pem" "${SCRIPT_DIR}/ca.cert.pem" \
       "${SCRIPT_DIR}/server.key.pem" "${SCRIPT_DIR}/server.cert.pem" \
       "${NSSDB_DIR}/cert8.db" "${NSSDB_DIR}/key3.db" "${NSSDB_DIR}/secmod.db"
