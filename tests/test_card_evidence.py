#!/usr/bin/env python3
"""Unit tests for scripts/card_evidence.py and run_modern_tests.py assertion IDs (Card 240)."""

from __future__ import annotations

import json
import os
import sys
import tempfile
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, "scripts"))

import card_evidence as ce  # noqa: E402
import run_modern_tests as rmt  # noqa: E402


def make_card(card_id, created, boxes):
    lines = [
        "ID: %s" % card_id,
        "TITLE: Sample test card",
        "PRIORITY: P1",
        "AREA: scripts",
        "STATUS: in-progress",
        "CREATED: %s" % created,
        "UPDATED: %s" % created,
        "",
        "ACCEPTANCE CRITERIA:",
    ]
    lines.extend(boxes)
    return "\n".join(lines) + "\n"


class TaggedAssertionAndResultsJsonTests(unittest.TestCase):
    def test_tagged_assertion_parsing_and_backward_compat(self):
        text = (
            "PASS untagged line 1\n"
            "PASS [h2-negotiated]: ALPN negotiated h2\n"
            "FAIL [h2-stream-reset]: expected RST_STREAM\n"
            "PASS [dup-id]: first pass\n"
            "FAIL [dup-id]: second fail overrides pass\n"
            "PASS [dup-id]: later pass cannot clear fail\n"
            "PASS [1, 2, 3] not a tag\n"
        )
        # Existing RESULT_LINE still counts both tagged and untagged PASS/FAIL lines.
        found = rmt.RESULT_LINE.findall(text)
        self.assertEqual(found.count("PASS"), 5)
        self.assertEqual(found.count("FAIL"), 2)

        parsed = rmt.parse_tagged_assertions(text)
        self.assertEqual(
            parsed,
            {
                "h2-negotiated": "PASS",
                "h2-stream-reset": "FAIL",
                "dup-id": "FAIL",
            },
        )

    def test_judge_untagged_and_tagged_unchanged(self):
        text = "PASS first\nPASS [tagged-1]: second\n"
        status, detail = rmt.judge(text, 2)
        self.assertEqual(status, "PASS")
        self.assertEqual(detail, "2 assertions")

        fail_text = "PASS first\nFAIL [tagged-1]: broken\n"
        status2, detail2 = rmt.judge(fail_text, 2)
        self.assertEqual(status2, "FAIL")
        self.assertIn("1 problem(s)", detail2)

    def test_results_json_combines_xpcshell_and_browser_js_runs(self):
        results = [
            rmt.Result("rz-a.htm", "rzTests-html", "PASS", "3 assertions", {"a1": "PASS"}),
            rmt.Result("rz-b.js", "rzTests-js", "PASS", "", {"b1": "PASS", "b2": "PASS"}),
            rmt.Result("rz-b.js", "rzTests-js-browser", "FAIL", "1 problem(s)", {"b1": "PASS", "b2": "FAIL"}),
            rmt.Result("rz-shell.js", "rzTests-js", "PASS", "", {"sh1": "PASS"}),
            rmt.Result("rz-shell.js", "rzTests-js-browser", "SKIP", "shell-only"),
            rmt.Result("rz-smoke.htm", "rzTests-html", "SMOKE", "no crash"),
        ]
        payload = rmt.build_results_payload(results)
        self.assertEqual(payload["version"], 1)
        tests = payload["tests"]

        self.assertEqual(tests["rz-a.htm"]["status"], "PASS")
        self.assertEqual(tests["rz-a.htm"]["assertions"], {"a1": "PASS"})

        # Browser failure makes combined status FAIL and b2 FAIL.
        self.assertEqual(tests["rz-b.js"]["status"], "FAIL")
        self.assertEqual(tests["rz-b.js"]["assertions"], {"b1": "PASS", "b2": "FAIL"})
        self.assertIn("rzTests-js", tests["rz-b.js"]["runs"])
        self.assertIn("rzTests-js-browser", tests["rz-b.js"]["runs"])

        # Shell-only JS test: xpcshell PASS + browser SKIP -> combined PASS.
        self.assertEqual(tests["rz-shell.js"]["status"], "PASS")
        self.assertEqual(tests["rz-shell.js"]["assertions"], {"sh1": "PASS"})

        self.assertEqual(tests["rz-smoke.htm"]["status"], "SMOKE")


class CardEvidenceVerificationTests(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory(prefix="rz_card_ev_")
        self.repo_root = self._tmp.name
        self.rztests_dir = os.path.join(self.repo_root, "rzTests")
        self.tests_dir = os.path.join(self.repo_root, "tests")
        os.makedirs(self.rztests_dir)
        os.makedirs(self.tests_dir)
        for name in ("rz-good.htm", "rz-bad.htm", "rz-js-ok.js"):
            with open(os.path.join(self.rztests_dir, name), "w", encoding="utf-8") as fh:
                fh.write("// sample\n")
        with open(os.path.join(self.tests_dir, "test_sample.py"), "w", encoding="utf-8") as fh:
            fh.write("# sample unittest\n")

        self.stage_results = {
            "vc6": "PASS",
            "build": "PASS",
            "tests": "PASS",
            "reftests": "PASS",
            "win95": "NOT RUN",
            "no_sse": "NOT RUN",
        }
        self.results_data = {
            "version": 1,
            "tests": {
                "rz-good.htm": {
                    "status": "PASS",
                    "detail": "2 assertions",
                    "assertions": {"ok-1": "PASS", "fail-1": "FAIL"},
                },
                "rz-bad.htm": {
                    "status": "FAIL",
                    "detail": "1 problem(s)",
                    "assertions": {"bad-1": "FAIL"},
                },
                "rz-js-ok.js": {
                    "status": "PASS",
                    "detail": "ok",
                    "assertions": {"js-1": "PASS"},
                },
            },
        }

    def tearDown(self):
        self._tmp.cleanup()

    def _verify(self, card_text, card_id="240", stage_results=None, results_data=None, unittest_runner=None):
        return ce.verify_card_evidence(
            card_text,
            card_id=card_id,
            stage_results=self.stage_results if stage_results is None else stage_results,
            results_data=self.results_data if results_data is None else results_data,
            repo_root=self.repo_root,
            rztests_dir=self.rztests_dir,
            unittest_runner=unittest_runner,
        )

    def test_valid_card_passes_and_lists_manual_boxes(self):
        card = make_card("240", "2026-12-08", [
            "- [x] Feature assertion works (test: rz-good.htm#ok-1, rz-js-ok.js#js-1)",
            "- [x] Builds cleanly on Linux (GCC 13) (gate: build)",
            "- [x] Passes VC6 audit (gate: vc6)",
            "- [x] Verified on physical Pentium II (manual: requires Win95 hardware (PII 266))",
        ])
        res = self._verify(card)
        self.assertTrue(res["ok"], res["problems"])
        self.assertEqual(res["problems"], [])
        self.assertEqual(len(res["manual_boxes"]), 1)
        self.assertEqual(res["manual_boxes"][0]["reason"], "requires Win95 hardware (PII 266)")

    def test_missing_annotation_fails(self):
        card = make_card("240", "2026-12-08", [
            "- [x] Feature works with no annotation",
            "- [x] Builds cleanly (no FAIL, no unchecked boxes above)",
        ])
        res = self._verify(card)
        self.assertFalse(res["ok"])
        self.assertEqual(len(res["problems"]), 2)
        self.assertTrue(all("missing evidence annotation" in p for p in res["problems"]), res["problems"])

    def test_unknown_test_file_fails(self):
        card = make_card("240", "2026-12-08", [
            "- [x] Nonexistent rzTest (test: rz-does-not-exist.htm#foo)",
            "- [x] Nonexistent unittest (test: tests/test_missing.py)",
        ])
        res = self._verify(card)
        self.assertFalse(res["ok"])
        self.assertEqual(len(res["problems"]), 2)
        self.assertTrue(all("unknown test file" in p for p in res["problems"]), res["problems"])

    def test_failed_linked_test_fails(self):
        card = make_card("240", "2026-12-08", [
            "- [x] Failing test file (test: rz-bad.htm)",
        ])
        res = self._verify(card)
        self.assertFalse(res["ok"])
        self.assertTrue(any("did not PASS" in p and "rz-bad.htm" in p for p in res["problems"]), res["problems"])

    def test_failed_linked_assertion_id_fails(self):
        card = make_card("240", "2026-12-08", [
            "- [x] Failing assertion ID (test: rz-good.htm#fail-1)",
            "- [x] Missing assertion ID (test: rz-good.htm#never-emitted)",
        ])
        res = self._verify(card)
        self.assertFalse(res["ok"])
        self.assertTrue(any("rz-good.htm#fail-1" in p and "status=FAIL" in p for p in res["problems"]), res["problems"])
        self.assertTrue(any("rz-good.htm#never-emitted" in p and "status=MISSING" in p for p in res["problems"]), res["problems"])

    def test_not_run_gate_stage_fails(self):
        card = make_card("240", "2026-12-08", [
            "- [x] Win95 imports clean (gate: win95)",
            "- [x] Zero SSE instructions (gate: no_sse)",
        ])
        res = self._verify(card)
        self.assertFalse(res["ok"])
        self.assertTrue(any("gate stage 'win95' is NOT RUN" in p for p in res["problems"]), res["problems"])
        self.assertTrue(any("gate stage 'no_sse' is NOT RUN" in p for p in res["problems"]), res["problems"])

    def test_more_than_half_manual_rule(self):
        # 2 of 4 manual (exact half) -> allowed.
        card_half = make_card("240", "2026-12-08", [
            "- [x] Builds (gate: build)",
            "- [x] VC6 (gate: vc6)",
            "- [x] Manual 1 (manual: hardware check 1)",
            "- [x] Manual 2 (manual: hardware check 2)",
        ])
        res_half = self._verify(card_half)
        self.assertTrue(res_half["ok"], res_half["problems"])
        self.assertEqual(len(res_half["manual_boxes"]), 2)

        # 3 of 4 manual (more than half) -> fails.
        card_over = make_card("240", "2026-12-08", [
            "- [x] Builds (gate: build)",
            "- [x] Manual 1 (manual: hardware check 1)",
            "- [x] Manual 2 (manual: hardware check 2)",
            "- [x] Manual 3 (manual: hardware check 3)",
        ])
        res_over = self._verify(card_over)
        self.assertFalse(res_over["ok"])
        self.assertEqual(len(res_over["manual_boxes"]), 3)
        self.assertTrue(any("more than half" in p for p in res_over["problems"]), res_over["problems"])

    def test_pre_cutoff_card_passes_with_warning(self):
        card = make_card("199", "2026-12-05", [
            "- [x] Legacy box without annotation",
            "- [x] Another legacy box",
        ])
        res = self._verify(card, card_id="199")
        self.assertTrue(res["ok"], res["problems"])
        self.assertFalse(res["enforced"])
        self.assertTrue(any("pre-cutoff" in w for w in res["warnings"]), res["warnings"])

    def test_created_on_or_after_cutoff_enforces_even_if_low_id(self):
        card = make_card("100", ce.CUTOFF_CREATED_DATE, [
            "- [x] Missing annotation on newly created card",
        ])
        res = self._verify(card, card_id="100")
        self.assertFalse(res["ok"])
        self.assertTrue(res["enforced"])
        self.assertTrue(any("missing evidence annotation" in p for p in res["problems"]), res["problems"])

    def test_cutoff_boundary_217_vs_218(self):
        card_217 = make_card("217", "2026-12-07", ["- [x] Legacy box"])
        res_217 = self._verify(card_217, card_id="217")
        self.assertTrue(res_217["ok"])
        self.assertFalse(res_217["enforced"])

        card_218 = make_card("218", "2026-12-07", ["- [x] Unannotated Wave 9 box"])
        res_218 = self._verify(card_218, card_id="218")
        self.assertFalse(res_218["ok"])
        self.assertTrue(res_218["enforced"])

    def test_unittest_file_reference_pass_and_fail(self):
        def fake_runner(_repo, _rel):
            return {
                "status": "PASS",
                "detail": "2 tests, 0 failures, 0 errors",
                "assertions": {"test_ok": "PASS", "test_bad": "FAIL"},
            }

        card_ok = make_card("240", "2026-12-08", [
            "- [x] Unit test passes (test: tests/test_sample.py#test_ok)",
        ])
        res_ok = self._verify(card_ok, unittest_runner=fake_runner)
        self.assertTrue(res_ok["ok"], res_ok["problems"])

        card_fail = make_card("240", "2026-12-08", [
            "- [x] Unit test fails (test: tests/test_sample.py#test_bad)",
        ])
        res_fail = self._verify(card_fail, unittest_runner=fake_runner)
        self.assertFalse(res_fail["ok"])
        self.assertTrue(any("tests/test_sample.py#test_bad" in p for p in res_fail["problems"]), res_fail["problems"])

    def test_multiple_annotations_rejected(self):
        card = make_card("240", "2026-12-08", [
            "- [x] Too many annotations (test: rz-good.htm) (gate: build)",
        ])
        res = self._verify(card)
        self.assertFalse(res["ok"])
        self.assertTrue(any("multiple annotations" in p for p in res["problems"]), res["problems"])

    def test_real_unittest_runner_pass_skip_fail_and_method_lookup(self):
        pass_skip_src = (
            "import unittest\n"
            "class RealCases(unittest.TestCase):\n"
            "    def test_ok(self):\n"
            "        self.assertEqual(2 + 2, 4)\n"
            "    @unittest.skip('skipped on purpose')\n"
            "    def test_skipped(self):\n"
            "        pass\n"
            "    @unittest.expectedFailure\n"
            "    def test_xfail(self):\n"
            "        self.assertEqual(1, 2)\n"
        )
        fail_src = (
            "import unittest\n"
            "class FailCases(unittest.TestCase):\n"
            "    def test_passes(self):\n"
            "        self.assertTrue(True)\n"
            "    def test_fails(self):\n"
            "        self.assertEqual(1, 2)\n"
        )
        all_skip_src = (
            "import unittest\n"
            "class AllSkipCases(unittest.TestCase):\n"
            "    @unittest.skip('all skipped')\n"
            "    def test_only_skip(self):\n"
            "        pass\n"
        )
        with open(os.path.join(self.tests_dir, "test_real_pass_and_skip.py"), "w", encoding="utf-8") as fh:
            fh.write(pass_skip_src)
        with open(os.path.join(self.tests_dir, "test_real_fail.py"), "w", encoding="utf-8") as fh:
            fh.write(fail_src)
        with open(os.path.join(self.tests_dir, "test_real_all_skipped.py"), "w", encoding="utf-8") as fh:
            fh.write(all_skip_src)

        # Direct unmocked run_unittest_file assertions
        r_ps = ce.run_unittest_file(self.repo_root, "tests/test_real_pass_and_skip.py")
        self.assertEqual(r_ps["status"], "PASS", r_ps)
        self.assertNotIn("None", r_ps["assertions"])
        self.assertEqual(r_ps["assertions"].get("test_ok"), "PASS")
        self.assertEqual(r_ps["assertions"].get("RealCases.test_ok"), "PASS")
        self.assertEqual(r_ps["assertions"].get("test_skipped"), "SKIP")
        self.assertEqual(r_ps["assertions"].get("RealCases.test_skipped"), "SKIP")
        self.assertEqual(r_ps["assertions"].get("test_xfail"), "XFAIL")

        r_fail = ce.run_unittest_file(self.repo_root, "tests/test_real_fail.py")
        self.assertEqual(r_fail["status"], "FAIL", r_fail)
        self.assertEqual(r_fail["assertions"].get("test_passes"), "PASS")
        self.assertEqual(r_fail["assertions"].get("test_fails"), "FAIL")

        r_all_skip = ce.run_unittest_file(self.repo_root, "tests/test_real_all_skipped.py")
        self.assertEqual(r_all_skip["status"], "FAIL", r_all_skip)
        self.assertEqual(r_all_skip["assertions"].get("test_only_skip"), "SKIP")

        # End-to-end card verification using the real unmocked runner
        card_ok = make_card("240", "2026-12-08", [
            "- [x] Passing method by short name (test: tests/test_real_pass_and_skip.py#test_ok)",
            "- [x] Passing method by qualified name (test: tests/test_real_pass_and_skip.py#RealCases.test_ok)",
        ])
        res_ok = self._verify(card_ok, unittest_runner=None)
        self.assertTrue(res_ok["ok"], res_ok["problems"])

        card_skip = make_card("240", "2026-12-08", [
            "- [x] Skipped method must fail (test: tests/test_real_pass_and_skip.py#test_skipped)",
            "- [x] Expected-fail method must fail (test: tests/test_real_pass_and_skip.py#test_xfail)",
        ])
        res_skip = self._verify(card_skip, unittest_runner=None)
        self.assertFalse(res_skip["ok"])
        self.assertTrue(
            any("test_skipped" in p and "status=SKIP" in p for p in res_skip["problems"]),
            res_skip["problems"],
        )
        self.assertTrue(
            any("test_xfail" in p and "status=XFAIL" in p for p in res_skip["problems"]),
            res_skip["problems"],
        )

        card_fail = make_card("240", "2026-12-08", [
            "- [x] Failing method must fail (test: tests/test_real_fail.py#test_fails)",
            "- [x] All-skipped file must fail (test: tests/test_real_all_skipped.py)",
        ])
        res_fail = self._verify(card_fail, unittest_runner=None)
        self.assertFalse(res_fail["ok"])
        self.assertTrue(
            any("test_fails" in p and "status=FAIL" in p for p in res_fail["problems"]),
            res_fail["problems"],
        )
        self.assertTrue(
            any("test_real_all_skipped.py" in p and "status=FAIL" in p for p in res_fail["problems"]),
            res_fail["problems"],
        )


if __name__ == "__main__":
    unittest.main()
