#!/usr/bin/env python3
"""Acceptance box evidence parsing and verification for gate.py --card (Card 240).

Enforces that every ticked acceptance box on cards with ID >= 218 or
CREATED >= 2026-12-08 ends with a verifiable evidence annotation:
  - (test: <file>[#<assertion-id>], ...)
  - (gate: <stage>)
  - (manual: <why it cannot be automated>)

Python 3 standard library only.
"""

from __future__ import annotations

import json
import os
import re
import subprocess
import sys

CUTOFF_CARD_ID = 218
CUTOFF_CREATED_DATE = "2026-12-08"

VALID_GATE_STAGES = ("vc6", "build", "tests", "reftests", "win95", "no_sse")

BOX_LINE_RE = re.compile(r"^\s*-\s+\[([ xX])\]\s*(.*)$")
ANNOTATION_INNER_RE = re.compile(r"^(test|gate|manual)\s*:\s*(.*)$", re.S)
HEADER_ID_RE = re.compile(r"^ID:\s*(\d+)\s*$", re.M)
HEADER_CREATED_RE = re.compile(r"^CREATED:\s*(\d{4}-\d{2}-\d{2})\s*$", re.M)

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
    """Extract numeric ID and CREATED date (YYYY-MM-DD) from card header."""
    m_id = HEADER_ID_RE.search(text)
    m_created = HEADER_CREATED_RE.search(text)
    return {
        "id": int(m_id.group(1)) if m_id else None,
        "created": m_created.group(1) if m_created else None,
    }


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


def verify_card_evidence(
    card_text,
    card_id,
    stage_results,
    results_data,
    repo_root,
    rztests_dir,
    unittest_runner=None,
):
    """Verify acceptance boxes in a card against gate stage and test results.

    Returns a dict:
      {
        "ok": bool,
        "problems": list[str],
        "warnings": list[str],
        "manual_boxes": list[{"text": str, "reason": str, "raw": str}],
        "enforced": bool,
        "total_boxes": int,
      }
    """
    header = parse_card_header(card_text)
    card_id_int = header["id"]
    if card_id_int is None and card_id is not None:
        digits = re.match(r"^(\d+)", str(card_id).strip())
        if digits:
            card_id_int = int(digits.group(1))
    created = header["created"]

    boxes = parse_acceptance_boxes(card_text)
    problems = []
    warnings = []
    manual_boxes = []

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
        }

    runner = unittest_runner or run_unittest_file
    unittest_cache = {}
    results_tests = (results_data or {}).get("tests", {})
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
    }
