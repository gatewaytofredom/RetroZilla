#!/usr/bin/env python3
"""Repeatable Mozilla NSS CA root (nssckbi) refresh tool for RetroZilla.

Fetches Mozilla NSS canonical certdata.txt at a pinned tag with SHA-256
verification (or uses --local-certdata for offline runs), regenerates
security/nss/lib/ckfw/builtins/certdata.c via certdata.py, bumps
NSS_BUILTINS_LIBRARY_VERSION_MINOR to the next even integer in nssckbi.h
when certdata.txt changes, and runs strict C89 compile + root-count checks.

Python 3 stdlib only.
"""

import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request

DEFAULT_NSS_TAG = "NSS_3_107_RTM"
DEFAULT_CERTDATA_URL = (
    "https://hg.mozilla.org/projects/nss/raw-file/"
    + DEFAULT_NSS_TAG
    + "/lib/ckfw/builtins/certdata.txt"
)
DEFAULT_CERTDATA_SHA256 = (
    "c99d6d3f8d3d4e47719ba2b648992f5b58b150128d3aca3c05c566d8dc98e116"
)


def repo_root():
    return os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def sha256_bytes(data):
    return hashlib.sha256(data).hexdigest()


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            chunk = f.read(65536)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


def fetch_certdata(url, expected_sha256):
    print("Fetching certdata.txt from: %s" % url)
    req = urllib.request.Request(
        url, headers={"User-Agent": "RetroZilla-update_nssckbi/1.0"}
    )
    with urllib.request.urlopen(req, timeout=60) as resp:
        if resp.status != 200:
            raise RuntimeError("HTTP %s fetching %s" % (resp.status, url))
        data = resp.read()
    actual = sha256_bytes(data)
    print("Downloaded %d bytes (sha256: %s)" % (len(data), actual))
    if expected_sha256 and actual.lower() != expected_sha256.lower():
        raise RuntimeError(
            "SHA-256 mismatch: expected %s, got %s" % (expected_sha256, actual)
        )
    return data, actual


def count_certdata_objects(certdata_txt_path):
    certs = 0
    trusts = 0
    with open(certdata_txt_path, "rb") as f:
        for raw_line in f:
            line = raw_line.decode("utf-8", errors="replace").strip()
            if line.startswith("#") or not line:
                continue
            if "CKA_CLASS" in line and "CKO_CERTIFICATE" in line:
                certs += 1
            elif "CKA_CLASS" in line and (
                "CKO_NSS_TRUST" in line or "CKO_TRUST" in line
            ):
                trusts += 1
    return certs, trusts


def count_generated_objects(certdata_c_path):
    with open(certdata_c_path, "rb") as f:
        text = f.read().decode("utf-8", errors="replace")
    m = re.search(
        r"nss_builtins_nObjects\s*=\s*\(?(\d+)\)?\s*;", text
    )
    if m:
        return int(m.group(1))
    # Fallback: count object array entries
    return len(re.findall(r"\{\s*\d+\s*,\s*nss_builtins_types_", text))


def bump_nssckbi_version(nssckbi_h_path):
    with open(nssckbi_h_path, "r", encoding="utf-8") as f:
        content = f.read()

    major_m = re.search(
        r"(#define\s+NSS_BUILTINS_LIBRARY_VERSION_MAJOR\s+)(\d+)", content
    )
    minor_m = re.search(
        r"(#define\s+NSS_BUILTINS_LIBRARY_VERSION_MINOR\s+)(\d+)", content
    )
    str_m = re.search(
        r'(#define\s+NSS_BUILTINS_LIBRARY_VERSION\s+)"(\d+)\.(\d+)"', content
    )
    if not (major_m and minor_m and str_m):
        raise RuntimeError("Could not parse version macros in %s" % nssckbi_h_path)

    major = int(major_m.group(2))
    old_minor = int(minor_m.group(2))
    # nssckbi.h rule: always an EVEN number; wrap to 0 after 98.
    if old_minor >= 98:
        new_minor = 0
    elif old_minor % 2 == 0:
        new_minor = old_minor + 2
    else:
        new_minor = old_minor + 1

    content = re.sub(
        r"(#define\s+NSS_BUILTINS_LIBRARY_VERSION_MINOR\s+)\d+",
        r"\g<1>%d" % new_minor,
        content,
        count=1,
    )
    content = re.sub(
        r'(#define\s+NSS_BUILTINS_LIBRARY_VERSION\s+)"\d+\.\d+"',
        r'\g<1>"%d.%d"' % (major, new_minor),
        content,
        count=1,
    )

    with open(nssckbi_h_path, "w", encoding="utf-8", newline="\n") as f:
        f.write(content)
    return "%d.%d" % (major, old_minor), "%d.%d" % (major, new_minor)


def verify_c89_compile(root, certdata_c_path):
    cc = os.environ.get("CC", "gcc")
    if shutil.which(cc) is None:
        print("WARNING: %s not found; skipping C89 compile check" % cc)
        return

    include_candidates = [
        os.path.join(root, "security/nss/lib/ckfw/builtins"),
        os.path.join(root, "security/nss/lib/ckfw"),
        os.path.join(root, "obj-linux-release/dist/include/nspr"),
        os.path.join(root, "obj-linux-release/dist/public/nss"),
        os.path.join(root, "obj-linux-release/dist/private/nss"),
    ]
    inc_flags = []
    for d in include_candidates:
        if os.path.isdir(d):
            inc_flags.extend(["-I", d])

    if not os.path.isdir(os.path.join(root, "obj-linux-release/dist/public/nss")):
        print(
            "WARNING: obj-linux-release/dist/public/nss not present; "
            "skipping full C89 compile check"
        )
        return

    with tempfile.NamedTemporaryFile(suffix=".o", delete=False) as tmp:
        obj_path = tmp.name
    try:
        cmd = [
            cc,
            "-std=c89",
            "-pedantic",
            "-Wall",
            "-Wno-unused-const-variable",
            "-c",
            certdata_c_path,
            "-o",
            obj_path,
        ] + inc_flags
        print("Running C89 compile check: %s" % " ".join(cmd))
        subprocess.check_call(cmd)
        print("C89 compile check PASSED.")
    finally:
        if os.path.exists(obj_path):
            os.remove(obj_path)


def main():
    parser = argparse.ArgumentParser(
        description="Refresh Mozilla NSS certdata.txt, regenerate certdata.c, and bump nssckbi.h"
    )
    parser.add_argument(
        "--tag",
        default=DEFAULT_NSS_TAG,
        help="NSS hg tag/commit to fetch (default: %s)" % DEFAULT_NSS_TAG,
    )
    parser.add_argument(
        "--url",
        default=None,
        help="Override certdata.txt URL (defaults to hg.mozilla.org for --tag)",
    )
    parser.add_argument(
        "--sha256",
        default=None,
        help="Expected SHA-256 hex digest (required if --tag/--url differs from pinned default, unless --skip-sha256)",
    )
    parser.add_argument(
        "--skip-sha256",
        action="store_true",
        help="Skip SHA-256 verification",
    )
    parser.add_argument(
        "--local-certdata",
        default=None,
        help="Use a local certdata.txt file instead of downloading",
    )
    parser.add_argument(
        "--force-bump",
        action="store_true",
        help="Bump nssckbi.h even if certdata.txt SHA-256 is unchanged",
    )
    parser.add_argument(
        "--no-bump",
        action="store_true",
        help="Do not bump nssckbi.h",
    )
    args = parser.parse_args()

    root = repo_root()
    builtins_dir = os.path.join(root, "security/nss/lib/ckfw/builtins")
    certdata_txt = os.path.join(builtins_dir, "certdata.txt")
    certdata_c = os.path.join(builtins_dir, "certdata.c")
    certdata_py = os.path.join(builtins_dir, "certdata.py")
    nssckbi_h = os.path.join(builtins_dir, "nssckbi.h")

    old_sha = sha256_file(certdata_txt) if os.path.exists(certdata_txt) else None

    if args.local_certdata:
        src_path = os.path.abspath(args.local_certdata)
        with open(src_path, "rb") as f:
            new_data = f.read()
        new_sha = sha256_bytes(new_data)
        print("Loaded local certdata.txt (%d bytes, sha256: %s)" % (len(new_data), new_sha))
        if args.sha256 and not args.skip_sha256:
            if new_sha.lower() != args.sha256.lower():
                raise RuntimeError(
                    "SHA-256 mismatch: expected %s, got %s" % (args.sha256, new_sha)
                )
        if os.path.abspath(src_path) != os.path.abspath(certdata_txt):
            with open(certdata_txt, "wb") as f:
                f.write(new_data)
    else:
        url = args.url or (
            "https://hg.mozilla.org/projects/nss/raw-file/"
            + args.tag
            + "/lib/ckfw/builtins/certdata.txt"
        )
        expected_sha = args.sha256
        if expected_sha is None and not args.skip_sha256 and url == DEFAULT_CERTDATA_URL:
            expected_sha = DEFAULT_CERTDATA_SHA256
        new_data, new_sha = fetch_certdata(url, expected_sha)
        with open(certdata_txt, "wb") as f:
            f.write(new_data)

    print("Generating %s via certdata.py..." % certdata_c)
    subprocess.check_call([sys.executable, certdata_py, certdata_txt, certdata_c])
    c_sha = sha256_file(certdata_c)
    print("Generated certdata.c (sha256: %s)" % c_sha)

    certs, trusts = count_certdata_objects(certdata_txt)
    gen_objs = count_generated_objects(certdata_c)
    print(
        "Smoke check: %d certificates, %d trust objects (%d total), %d generated objects"
        % (certs, trusts, certs + trusts, gen_objs)
    )
    if certs < 100 or trusts < 100 or gen_objs < 200:
        raise RuntimeError("Root-count smoke check failed: too few objects")

    verify_c89_compile(root, certdata_c)

    if not args.no_bump and (args.force_bump or old_sha != new_sha):
        old_ver, new_ver = bump_nssckbi_version(nssckbi_h)
        print("Bumped nssckbi.h library version: %s -> %s" % (old_ver, new_ver))
    else:
        print("nssckbi.h version unchanged (certdata.txt unchanged or --no-bump set)")


if __name__ == "__main__":
    main()
