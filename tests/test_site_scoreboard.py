#!/usr/bin/env python3
"""Unit tests for scripts/site_scoreboard.py."""

import os
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import site_scoreboard as sb


class TestSiteScoreboard(unittest.TestCase):
    def setUp(self):
        self.tmpdir = tempfile.mkdtemp(prefix="rz-test-sb-")

    def tearDown(self):
        shutil.rmtree(self.tmpdir, ignore_errors=True)

    def test_blank_viewport_with_busy_chrome_classified_blank(self):
        if shutil.which("convert") is None or shutil.which("identify") is None:
            self.skipTest("ImageMagick convert/identify not installed")
        img = os.path.join(self.tmpdir, "blank_chrome.png")
        # 1024x768 white canvas with dark/gray top chrome (135px) and bottom bar (25px).
        subprocess.run([
            "convert", "-size", "1024x768", "xc:white",
            "-fill", "#d4d0c8", "-draw", "rectangle 0,0 1023,134",
            "-fill", "#316ac5", "-draw", "rectangle 10,30 300,52",
            "-fill", "#d4d0c8", "-draw", "rectangle 0,743 1023,767",
            "-fill", "#808080", "-draw", "rectangle 1006,135 1023,742",
            img,
        ], check=True)
        stats = sb.image_stats(img)
        self.assertIsNotNone(stats["coverage"])
        self.assertLess(stats["coverage"], sb.BLANK_COVERAGE)

    def test_rendered_content_classified_non_blank(self):
        if shutil.which("convert") is None or shutil.which("identify") is None:
            self.skipTest("ImageMagick convert/identify not installed")
        img = os.path.join(self.tmpdir, "content.png")
        subprocess.run([
            "convert", "-size", "1024x768", "xc:white",
            "-fill", "#d4d0c8", "-draw", "rectangle 0,0 1023,134",
            "-fill", "#112233", "-draw", "rectangle 100,200 600,500",
            img,
        ], check=True)
        stats = sb.image_stats(img)
        self.assertIsNotNone(stats["coverage"])
        self.assertGreaterEqual(stats["coverage"], sb.BLANK_COVERAGE)

    def test_count_js_errors_captures_jsdiagnostics(self):
        log_path = os.path.join(self.tmpdir, "site.log")
        with open(log_path, "w") as f:
            f.write("normal log line\n")
            f.write("--- JSDiagnostics ---\n")
            f.write("-1438127680[56a5f409]: file https://example.com/a.js, line 2: ReferenceError: globalThis is not defined\n")
            f.write("JavaScript error: https://example.com/b.js, line 10: SyntaxError: missing ;\n")
        self.assertEqual(sb.count_js_errors(log_path), 2)

    def test_sites_txt_has_at_least_20_urls(self):
        sites = sb.load_sites(os.path.join(ROOT, "tests", "sites.txt"), None)
        self.assertGreaterEqual(len(sites), 20)


if __name__ == "__main__":
    unittest.main()
