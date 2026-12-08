#!/usr/bin/env python3
"""Acceptance box evidence and proof verification for gate.py --card (Cards 240, 241).

Enforces that every ticked acceptance box on cards with ID >= 218 or
CREATED >= 2026-12-08 ends with a verifiable evidence annotation:
  - (test: <file>[#<assertion-id>], ...)
  - (gate: <stage>)
  - (manual: <why it cannot be automated>)

For cards in feature areas (AREA other than scripts/docs/build), also verifies
that every (test: ...) box points at at least one test with a sidecar 'proof'
block whose negative-control proof run PASSes, unless the card header declares
'PROOF: none (<reason>)'.

Python 3 standard library only.
"""

from __future__ import annotations

import json
import os
import re
import subprocess
import sys
import tempfile

CUTOFF_CARD_ID = 218
CUTOFF_CREATED_DATE = "2026-12-08"

VALID_GATE_STAGES = ("vc6", "build", "tests", "reftests", "win95", "no_sse")
NON_FEATURE_AREA_TOKENS = frozenset((
    "scripts", "docs", "build", "tests", "testing", "tools", "rztests", "ci",
))

BOX_LINE_RE = re.compile(r"^\s*-\s+\[([ xX])\]\s*(.*)$")
ANNOTATION_INNER_RE = re.compile(r"^(test|gate|manual)\s*:\s*(.*)$", re.S)
HEADER_ID_RE = re.compile(r"^ID:\s*(\d+)\s*$", re.M)
HEADER_CREATED_RE = re.compile(r"^CREATED:\s*(\d{4}-\d{2}-\d{2})\s*$", re.M)
HEADER_AREA_RE = re.compile(r"^AREA:\s*(.+?)\s*$", re.M)
HEADER_PROOF_RE = re.compile(r"^PROOF:\s*(.+?)\s*$", re.M)
PROOF_NONE_RE = re.compile(r"^none\s*\((.+)\)\s*$", re.I)

_UNITTEST_MARKER = "__RZ_UNITTEST_JSON__"
_UNITTEST_HARNESS = (
    "import json, os, sys, unittest\n"
    "path = os.path.abspath(sys.argv[1])\n"
    "class RecordingResult(unittest.TestResult):\n"
    "    def __init__(self):\n"
    "        super().__init__()\n"
    "        self.assertions = {}\n"
    "        self.passed = 0\n"
    "    def _record(self, test, status):\n"
    "        m = getattr(test, '_testMethodName', str(test))\n"
    "        c = test.__class__.__name__\n"
    "        for key in (m, c + '.' + m):\n"
    "            if self.assertions.get(key) == 'FAIL':\n"
    "                continue\n"
    "            self.assertions[key] = status\n"
    "    def addSuccess(self, test):\n"
    "        super().addSuccess(test)\n"
    "        self.passed += 1\n"
    "        self._record(test, 'PASS')\n"
    "    def addFailure(self, test, err):\n"
    "        super().addFailure(test, err)\n"
    "        self._record(test, 'FAIL')\n"
    "    def addError(self, test, err):\n"
    "        super().addError(test, err)\n"
    "        self._record(test, 'FAIL')\n"
    "    def addUnexpectedSuccess(self, test):\n"
    "        super().addUnexpectedSuccess(test)\n"
    "        self._record(test, 'FAIL')\n"
    "    def addSkip(self, test, reason):\n"
    "        super().addSkip(test, reason)\n"
    "        self._record(test, 'SKIP')\n"
    "    def addExpectedFailure(self, test, err):\n"
    "        super().addExpectedFailure(test, err)\n"
    "        self._record(test, 'XFAIL')\n"
    "loader = unittest.TestLoader()\n"
    "suite = loader.discover(os.path.dirname(path), pattern=os.path.basename(path))\n"
    "res = RecordingResult()\n"
    "suite.run(res)\n"
    "ok = res.wasSuccessful() and res.passed > 0\n"
    "payload = {\n"
    "    'status': 'PASS' if ok else 'FAIL',\n"
    "    'detail': '%d tests (%d passed, %d skipped, %d failures, %d errors)' % (\n"
    "        res.testsRun, res.passed, len(res.skipped), len(res.failures), len(res.errors)),\n"
    "    'assertions': res.assertions,\n"
    "}\n"
    "print('__RZ_UNITTEST_JSON__' + json.dumps(payload))\n"
)


def parse_card_header(text):
    """Extract numeric ID, CREATED date, AREA, and optional PROOF header."""
    m_id = HEADER_ID_RE.search(text)
    m_created = HEADER_CREATED_RE.search(text)
    m_area = HEADER_AREA_RE.search(text)
    m_proof = HEADER_PROOF_RE.search(text)
    return {
        "id": int(m_id.group(1)) if m_id else None,
        "created": m_created.group(1) if m_created else None,
        "area": m_area.group(1).strip() if m_area else None,
        "proof_raw": m_proof.group(1).strip() if m_proof else None,
    }


def is_feature_area(area):
    """Return True if AREA names a runtime/feature area (not scripts/docs/build)."""
    if not area:
        return False
    tokens = []
    for part in re.split(r"[+,]", area):
        lead = part.strip().split("/", 1)[0].strip().lower()
        if lead:
            tokens.append(lead)
    if not tokens:
        return False
    return any(tok not in NON_FEATURE_AREA_TOKENS for tok in tokens)


def parse_proof_header(proof_raw):
    """Parse optional 'PROOF: none (<reason>)' card header.

    Returns (exempt, reason, error).
    """
    if proof_raw is None:
        return False, None, None
    m = PROOF_NONE_RE.match(proof_raw.strip())
    if m and m.group(1).strip():
        return True, m.group(1).strip(), None
    return (
        False,
        None,
        "malformed PROOF header '%s' (expected 'PROOF: none (<reason>)')" % proof_raw,
    )


def requires_evidence(card_id_int, created_date):
    """Return True if the card falls on or after the Card 240 enforcement cutoff."""
    if card_id_int is not None and card_id_int >= CUTOFF_CARD_ID:
        return True
    if created_date is not None and created_date >= CUTOFF_CREATED_DATE:
        return True
    return False


def _split_trailing_parens(text):
    """If text ends with a balanced (...) group, return (prefix, inner).
    Otherwise return (text, None)."""
    s = text.rstrip()
    if not s.endswith(")"):
        return s, None
    depth = 0
    for idx in range(len(s) - 1, -1, -1):
        ch = s[idx]
        if ch == ")":
            depth += 1
        elif ch == "(":
            depth -= 1
            if depth == 0:
                return s[:idx].rstrip(), s[idx + 1 : -1]
    return s, None


def extract_trailing_annotation(box_text):
    """Extract a single trailing (test|gate|manual: ...) annotation from box text.

    Returns (kind, payload, body):
      - kind is 'test', 'gate', 'manual', 'error', or None (no annotation).
      - payload is the stripped annotation body (or error message when kind=='error').
      - body is the box text with the trailing annotation removed.
    """
    prefix, inner = _split_trailing_parens(box_text)
    if inner is None:
        return None, None, box_text.strip()
    m = ANNOTATION_INNER_RE.match(inner.strip())
    if not m:
        return None, None, box_text.strip()
    kind = m.group(1)
    payload = m.group(2).strip()
    # Reject duplicate trailing annotations such as "(test: a.htm) (gate: build)".
    _, prev_inner = _split_trailing_parens(prefix)
    if prev_inner is not None and ANNOTATION_INNER_RE.match(prev_inner.strip()):
        return "error", "multiple annotations on one acceptance box", prefix
    return kind, payload, prefix


def parse_test_refs(payload):
    """Parse comma-separated test references '<file>[#<assertion-id>]'.

    Returns (refs, errors) where refs is a list of (file_ref, assertion_id_or_None).
    """
    refs = []
    errors = []
    if not payload or not payload.strip():
        return refs, ["empty test annotation"]
    for raw_item in payload.split(","):
        item = raw_item.strip()
        if not item:
            errors.append("empty entry in test annotation")
            continue
        if "#" in item:
            file_ref, aid = item.split("#", 1)
            file_ref = file_ref.strip()
            aid = aid.strip()
            if not file_ref or not aid:
                errors.append("malformed test reference '%s'" % item)
                continue
            refs.append((file_ref, aid))
        else:
            refs.append((item, None))
    return refs, errors


def parse_acceptance_boxes(text):
    """Return list of acceptance box records found in card text."""
    boxes = []
    for line_no, line in enumerate(text.splitlines(), 1):
        m = BOX_LINE_RE.match(line)
        if not m:
            continue
        boxes.append({
            "line_no": line_no,
            "checked": m.group(1).lower() == "x",
            "text": m.group(2),
            "raw": line.strip(),
        })
    return boxes


def run_unittest_file(repo_root, rel_path, timeout=120):
    """Run a stdlib unittest file under tests/ in an isolated Python subprocess.

    Returns {'status': 'PASS'|'FAIL', 'detail': str, 'assertions': {name: 'PASS'|'FAIL'}}.
    """
    abs_path = os.path.join(repo_root, rel_path)
    try:
        proc = subprocess.run(
            [sys.executable, "-c", _UNITTEST_HARNESS, abs_path],
            cwd=repo_root,
            timeout=timeout,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
        )
        out = proc.stdout.decode("utf-8", "replace")
    except subprocess.TimeoutExpired:
        return {"status": "FAIL", "detail": "unittest timed out", "assertions": {}}
    except OSError as exc:
        return {"status": "FAIL", "detail": "unittest launch error: %s" % exc, "assertions": {}}

    for line in reversed(out.splitlines()):
        if line.startswith(_UNITTEST_MARKER):
            try:
                return json.loads(line[len(_UNITTEST_MARKER):])
            except ValueError:
                break
    return {
        "status": "FAIL",
        "detail": "unittest produced no result (rc=%s)" % proc.returncode,
        "assertions": {},
    }


def _normalize_rztest_name(file_ref):
    norm = file_ref.replace("\\", "/")
    if norm.startswith("rzTests/"):
        return norm[len("rzTests/"):]
    return norm


def _is_unittest_ref(file_ref):
    norm = file_ref.replace("\\", "/")
    return norm.startswith("tests/") and norm.endswith(".py")


def _load_proof_specs(rztests_dir):
    """Load sidecar 'proof' definitions keyed by rzTests filename."""
    if not rztests_dir or not os.path.isdir(rztests_dir):
        return {}
    expected_path = os.path.join(rztests_dir, "expected-results.json")
    if os.path.isfile(expected_path):
        import run_modern_tests
        return run_modern_tests.load_expected_results(rztests_dir).get("proof", {})
    exp_dir = os.path.join(rztests_dir, "expectations")
    if not os.path.isdir(exp_dir):
        return {}
    specs = {}
    for fn in sorted(os.listdir(exp_dir)):
        if not fn.endswith(".json"):
            continue
        full = os.path.join(exp_dir, fn)
        with open(full, encoding="utf-8") as fh:
            data = json.load(fh)
        if isinstance(data, dict) and "proof" in data:
            target = data.get("file") or (fn[:-5] + ".htm")
            specs[target] = data["proof"]
    return specs


def run_proof_test(repo_root, test_name, rztests_dir=None, timeout=180):
    """Run run_modern_tests.py --proof --only <test_name> and return its proof entry."""
    script = os.path.join(repo_root, "scripts", "run_modern_tests.py")
    env = dict(os.environ)
    if rztests_dir:
        env["RZ_RZTESTS_DIR"] = rztests_dir
    with tempfile.TemporaryDirectory(prefix="rz_proof_gate_") as tmp:
        json_path = os.path.join(tmp, "proof.json")
        cmd = [
            sys.executable,
            script,
            "--proof",
            "--only",
            test_name,
            "--results-json",
            json_path,
        ]
        try:
            proc = subprocess.run(
                cmd,
                cwd=repo_root,
                env=env,
                timeout=timeout,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
            )
            out = proc.stdout.decode("utf-8", "replace")
        except subprocess.TimeoutExpired:
            return {"status": "FAIL", "detail": "proof runner timed out", "assertions": {}}
        except OSError as exc:
            return {"status": "FAIL", "detail": "proof runner launch error: %s" % exc, "assertions": {}}

        if os.path.isfile(json_path):
            try:
                with open(json_path, encoding="utf-8") as fh:
                    payload = json.load(fh)
                entry = payload.get("proof", {}).get(test_name)
                if isinstance(entry, dict):
                    return entry
            except (OSError, ValueError):
                pass
        tail = out.strip().splitlines()[-1] if out.strip() else "no output"
        return {
            "status": "FAIL",
            "detail": "proof runner produced no result (rc=%s: %s)" % (proc.returncode, tail),
            "assertions": {},
        }


def verify_card_evidence(
    card_text,
    card_id,
    stage_results,
    results_data,
    repo_root,
    rztests_dir,
    unittest_runner=None,
    proof_runner=None,
    expectations=None,
):
    """Verify acceptance boxes and proof runs in a card against gate results.

    Returns a dict:
      {
        "ok": bool,
        "problems": list[str],
        "warnings": list[str],
        "manual_boxes": list[{"text": str, "reason": str, "raw": str}],
        "enforced": bool,
        "total_boxes": int,
        "proof_exempt_reason": str | None,
        "proof_results": dict[str, dict],
      }
    """
    header = parse_card_header(card_text)
    card_id_int = header["id"]
    if card_id_int is None and card_id is not None:
        digits = re.match(r"^(\d+)", str(card_id).strip())
        if digits:
            card_id_int = int(digits.group(1))
    created = header["created"]
    area = header["area"]

    boxes = parse_acceptance_boxes(card_text)
    problems = []
    warnings = []
    manual_boxes = []
    proof_results = {}

    proof_exempt, proof_exempt_reason, proof_hdr_err = parse_proof_header(header["proof_raw"])
    if proof_hdr_err:
        problems.append(proof_hdr_err)

    for box in boxes:
        if not box["checked"]:
            problems.append("unchecked acceptance box: %s" % box["raw"])

    enforced = requires_evidence(card_id_int, created)
    if not enforced:
        warnings.append(
            "pre-cutoff card (ID=%s, CREATED=%s); box evidence annotations not enforced"
            % (card_id_int if card_id_int is not None else "unknown", created or "unknown")
        )
        return {
            "ok": not problems,
            "problems": problems,
            "warnings": warnings,
            "manual_boxes": manual_boxes,
            "enforced": False,
            "total_boxes": len(boxes),
            "proof_exempt_reason": proof_exempt_reason,
            "proof_results": proof_results,
        }

    if expectations is not None:
        proof_specs = expectations.get("proof", {})
    else:
        try:
            proof_specs = _load_proof_specs(rztests_dir)
        except ValueError as exc:
            problems.append("expectations error: %s" % exc)
            proof_specs = {}

    feature_area = is_feature_area(area)
    runner = unittest_runner or run_unittest_file
    p_runner = proof_runner or run_proof_test
    unittest_cache = {}
    proof_cache = {}
    results_tests = (results_data or {}).get("tests", {})
    results_proof = (results_data or {}).get("proof", {})
    stage_map = stage_results or {}

    for box in boxes:
        if not box["checked"]:
            continue
        kind, payload, body = extract_trailing_annotation(box["text"])
        if kind == "error":
            problems.append("%s: %s" % (payload, box["raw"]))
            continue
        if kind is None:
            problems.append("missing evidence annotation on box: %s" % box["raw"])
            continue

        if kind == "manual":
            if not payload:
                problems.append("empty manual reason on box: %s" % box["raw"])
            else:
                manual_boxes.append({
                    "text": body,
                    "reason": payload,
                    "raw": box["raw"],
                })
            continue

        if kind == "gate":
            stage = payload.strip()
            if stage not in VALID_GATE_STAGES:
                problems.append("unknown gate stage '%s' on box: %s" % (stage, box["raw"]))
                continue
            st = stage_map.get(stage, "NOT RUN")
            if st != "PASS":
                problems.append(
                    "gate stage '%s' is %s (must be PASS): %s" % (stage, st, box["raw"])
                )
            continue

        if kind == "test":
            refs, parse_errs = parse_test_refs(payload)
            for err in parse_errs:
                problems.append("%s: %s" % (err, box["raw"]))
            box_has_proof_test = False
            for file_ref, aid in refs:
                if _is_unittest_ref(file_ref):
                    norm_ref = file_ref.replace("\\", "/")
                    full_path = os.path.join(repo_root, norm_ref)
                    if not os.path.isfile(full_path):
                        problems.append("unknown test file '%s': %s" % (file_ref, box["raw"]))
                        continue
                    if norm_ref not in unittest_cache:
                        unittest_cache[norm_ref] = runner(repo_root, norm_ref)
                    entry = unittest_cache[norm_ref]
                    if entry.get("status") != "PASS":
                        problems.append(
                            "linked test '%s' did not PASS (status=%s): %s"
                            % (norm_ref, entry.get("status", "UNKNOWN"), box["raw"])
                        )
                    if aid is not None:
                        aid_st = entry.get("assertions", {}).get(aid)
                        if aid_st != "PASS":
                            problems.append(
                                "linked assertion '%s#%s' did not PASS (status=%s): %s"
                                % (norm_ref, aid, aid_st or "MISSING", box["raw"])
                            )
                else:
                    test_name = _normalize_rztest_name(file_ref)
                    full_path = os.path.join(rztests_dir, test_name)
                    if not os.path.isfile(full_path):
                        problems.append("unknown test file '%s': %s" % (file_ref, box["raw"]))
                        continue
                    entry = results_tests.get(test_name)
                    if entry is None:
                        problems.append(
                            "linked test '%s' did not run in this gate run: %s"
                            % (test_name, box["raw"])
                        )
                        continue
                    if entry.get("status") != "PASS":
                        problems.append(
                            "linked test '%s' did not PASS (status=%s): %s"
                            % (test_name, entry.get("status", "UNKNOWN"), box["raw"])
                        )
                    if aid is not None:
                        aid_st = entry.get("assertions", {}).get(aid)
                        if aid_st != "PASS":
                            problems.append(
                                "linked assertion '%s#%s' did not PASS (status=%s): %s"
                                % (test_name, aid, aid_st or "MISSING", box["raw"])
                            )
                    if test_name in proof_specs:
                        box_has_proof_test = True
                        if not proof_exempt:
                            p_entry = results_proof.get(test_name)
                            if p_entry is None:
                                if test_name not in proof_cache:
                                    proof_cache[test_name] = p_runner(
                                        repo_root, test_name, rztests_dir=rztests_dir
                                    )
                                p_entry = proof_cache[test_name]
                            proof_results[test_name] = p_entry
                            if p_entry.get("status") != "PASS":
                                problems.append(
                                    "proof run for '%s' did not PASS (status=%s: %s): %s"
                                    % (
                                        test_name,
                                        p_entry.get("status", "UNKNOWN"),
                                        p_entry.get("detail", "no detail"),
                                        box["raw"],
                                    )
                                )
            if feature_area and not proof_exempt and refs and not box_has_proof_test:
                problems.append(
                    "feature-area card (AREA=%s) requires at least one linked test with a "
                    "'proof' sidecar block (or 'PROOF: none (<reason>)' in card header): %s"
                    % (area, box["raw"])
                )

    total_boxes = len(boxes)
    if total_boxes > 0 and len(manual_boxes) * 2 > total_boxes:
        problems.append(
            "too many manual boxes: %d of %d boxes are manual (more than half)"
            % (len(manual_boxes), total_boxes)
        )

    return {
        "ok": not problems,
        "problems": problems,
        "warnings": warnings,
        "manual_boxes": manual_boxes,
        "enforced": True,
        "total_boxes": total_boxes,
        "proof_exempt_reason": proof_exempt_reason,
        "proof_results": proof_results,
    }
