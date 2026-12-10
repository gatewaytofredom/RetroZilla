#!/usr/bin/env python3
"""Unit tests for scripts/check_commit_msg.py."""

from __future__ import annotations

import os
import sys
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, "scripts"))

import check_commit_msg as ccm  # noqa: E402

GOOD_FIX = (
    "fix(img): bound the GIF extension block length\n"
    "\n"
    "A chunked animated GIF could free the same buffer twice in Close().\n"
    "Track ownership once so the second free is skipped.\n"
)


class CommitMessageTests(unittest.TestCase):
    def test_good_message_passes(self) -> None:
        self.assertEqual(ccm.check_message(GOOD_FIX), [])

    def test_docs_without_body_passes(self) -> None:
        self.assertEqual(ccm.check_message("docs(precheck): describe the two tiers\n"), [])

    def test_bad_subject_format_rejected(self) -> None:
        self.assertTrue(ccm.check_message("Fixed some stuff\n"))

    def test_subject_too_long_rejected(self) -> None:
        subject = "docs: " + "x" * 80
        self.assertTrue(any("limit" in p for p in ccm.check_message(subject + "\n")))

    def test_trailing_period_rejected(self) -> None:
        self.assertTrue(any("period" in p for p in ccm.check_message("docs: add a note.\n")))

    def test_fix_without_body_rejected(self) -> None:
        self.assertTrue(any("body" in p for p in ccm.check_message("fix(img): bound the length\n")))

    def test_trailer_only_body_does_not_count(self) -> None:
        msg = "fix(img): bound the length\n\nCo-Authored-By: Someone <a@b.c>\n"
        self.assertTrue(any("body" in p for p in ccm.check_message(msg)))

    def test_missing_blank_line_rejected(self) -> None:
        msg = "fix(img): bound the length\nbody starts right away\n"
        self.assertTrue(any("blank" in p for p in ccm.check_message(msg)))

    def test_em_dash_rejected(self) -> None:
        msg = GOOD_FIX + "Extra note \u2014 with a dash.\n"
        self.assertTrue(any("em-dash" in p for p in ccm.check_message(msg)))

    def test_card_number_in_subject_rejected(self) -> None:
        msg = "fix(img): card 250 ICO offset wrap\n\nBody line here.\n"
        self.assertTrue(any("card" in p for p in ccm.check_message(msg)))

    def test_card_number_in_body_rejected(self) -> None:
        msg = GOOD_FIX + "\nSee Card 289 for details.\n"
        self.assertTrue(any("card" in p for p in ccm.check_message(msg)))

    def test_card_trailer_rejected(self) -> None:
        self.assertTrue(any("card" in p for p in ccm.check_message(GOOD_FIX + "\nCard: 289\n")))

    def test_kanban_scope_rejected(self) -> None:
        self.assertTrue(any("kanban" in p for p in ccm.check_message("chore(kanban): move a card\n")))

    def test_ordinary_words_are_not_card_references(self) -> None:
        msg = "docs: explain the graphics card driver quirk\n"
        self.assertEqual(ccm.check_message(msg), [])

    def test_merge_and_fixup_exempt(self) -> None:
        self.assertEqual(ccm.check_message("Merge branch 'x' into nightly\n"), [])
        self.assertEqual(ccm.check_message("fixup! fix(img): bound the length\n"), [])

    def test_git_comment_lines_ignored(self) -> None:
        msg = GOOD_FIX + "# Please enter the commit message\n# card 123 in a comment\n"
        self.assertEqual(ccm.check_message(msg), [])

    def test_long_body_line_rejected_but_trailer_and_url_ok(self) -> None:
        long_line = "w" * 120
        self.assertTrue(any("limit" in p for p in ccm.check_message(GOOD_FIX + long_line + "\n")))
        ok = GOOD_FIX + "Co-Authored-By: " + "N" * 120 + " <a@b.c>\n"
        self.assertEqual(ccm.check_message(ok), [])


if __name__ == "__main__":
    unittest.main()
