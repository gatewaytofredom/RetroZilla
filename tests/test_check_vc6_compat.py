#!/usr/bin/env python3
"""Unit tests for scripts/check_vc6_compat.py (Card 186)."""

from __future__ import annotations

import os
import sys
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, "scripts"))

import check_vc6_compat as vc6  # noqa: E402


def make_diff(path: str, added_lines: list[str], start_line: int = 1) -> str:
    body = "\n".join("+" + line for line in added_lines)
    return (
        f"diff --git a/{path} b/{path}\n"
        f"--- a/{path}\n"
        f"+++ b/{path}\n"
        f"@@ -0,0 +{start_line},{len(added_lines)} @@\n"
        f"{body}\n"
    )


class CheckVC6CompatTests(unittest.TestCase):
    def test_oversized_single_and_multiline_string_literal_rejected(self) -> None:
        chunk = "a" * 700
        src = (
            'static const char kBig[] =\n'
            f'  "{chunk}"\n'
            f'  "{chunk}"\n'
            f'  "{chunk}";\n'
        )
        diff = make_diff("dom/src/base/shims/test.cpp", src.splitlines())
        files = {"dom/src/base/shims/test.cpp": src}
        errors, _ = vc6.check_diff_text(diff, ["M\tdom/src/base/shims/test.cpp"], files.get)
        self.assertTrue(any("C2026" in e for e in errors), errors)

    def test_chunked_string_literals_pass(self) -> None:
        chunk = "a" * 1800
        src = (
            f'static const char kPart1[] = "{chunk}";\n'
            f'static const char kPart2[] = "{chunk}";\n'
        )
        diff = make_diff("dom/src/base/shims/test.cpp", src.splitlines())
        files = {"dom/src/base/shims/test.cpp": src}
        errors, _ = vc6.check_diff_text(diff, ["M\tdom/src/base/shims/test.cpp"], files.get)
        self.assertEqual(errors, [])

    def test_unspaced_nested_template_rejected_but_bitshift_allowed(self) -> None:
        bad_src = "nsTArray<nsRefPtr<nsIFrame>> frames;\n"
        diff = make_diff("layout/generic/test.cpp", bad_src.splitlines())
        errors, _ = vc6.check_diff_text(diff, ["M\tlayout/generic/test.cpp"], {"layout/generic/test.cpp": bad_src}.get)
        self.assertTrue(any("unspaced `>>`" in e for e in errors), errors)

        ok_src = "nsTArray<nsRefPtr<nsIFrame> > frames;\nint x = (a < b) ? (c >> 2) : 0;\n"
        diff_ok = make_diff("layout/generic/test.cpp", ok_src.splitlines())
        errors_ok, _ = vc6.check_diff_text(diff_ok, ["M\tlayout/generic/test.cpp"], {"layout/generic/test.cpp": ok_src}.get)
        self.assertEqual(errors_ok, [])

    def test_c99_math_and_unguarded_snprintf_rejected(self) -> None:
        bad_src = (
            "double v = round(x) + fmax(a, b);\n"
            "snprintf(buf, sizeof(buf), \"%d\", 1);\n"
        )
        diff = make_diff("gfx/src/test.cpp", bad_src.splitlines())
        errors, _ = vc6.check_diff_text(diff, ["M\tgfx/src/test.cpp"], {"gfx/src/test.cpp": bad_src}.get)
        self.assertTrue(any("C99 math helper" in e for e in errors), errors)
        self.assertTrue(any("unguarded `snprintf()`" in e for e in errors), errors)

        ok_src = (
            "double v = floor(x + 0.5);\n"
            "PR_snprintf(buf, sizeof(buf), \"%d\", 1);\n"
            "#ifdef _MSC_VER\n"
            "_snprintf(buf, sizeof(buf), \"%d\", 1);\n"
            "#else\n"
            "snprintf(buf, sizeof(buf), \"%d\", 1);\n"
            "#endif\n"
            "obj.round(x);\n"
        )
        diff_ok = make_diff("gfx/src/test.cpp", ok_src.splitlines())
        errors_ok, _ = vc6.check_diff_text(diff_ok, ["M\tgfx/src/test.cpp"], {"gfx/src/test.cpp": ok_src}.get)
        self.assertEqual(errors_ok, [])

    def test_em_dash_rejected_in_code_docs_and_kanban(self) -> None:
        for path in ("gfx/src/foo.cpp", "docs/guide.md", "kanban/01-backlog/999-test.txt"):
            src = "/* bad \u2014 dash */\n"
            diff = make_diff(path, src.splitlines())
            errors, _ = vc6.check_diff_text(diff, [f"M\t{path}"], {path: src}.get)
            self.assertTrue(any("em-dash" in e for e in errors), (path, errors))

    def test_js_mak_sync_check(self) -> None:
        mk_diff = make_diff("js/src/Makefile.in", ["\t\tjslazy.c \\"])
        errors_bad, _ = vc6.check_diff_text(mk_diff, ["M\tjs/src/Makefile.in"], {"js/src/js.mak": "SOURCE=.\\jsmap.c\n"}.get)
        self.assertTrue(any("js/src/js.mak" in e for e in errors_bad), errors_bad)

        errors_ok, _ = vc6.check_diff_text(mk_diff, ["M\tjs/src/Makefile.in"], {"js/src/js.mak": "SOURCE=.\\jslazy.c\n"}.get)
        self.assertEqual(errors_ok, [])

    def test_css_prop_list_sync_check(self) -> None:
        prop_diff = make_diff(
            "layout/style/nsCSSPropList.h",
            [
                "CSS_PROP_SHORTHAND(place-items, place_items, PlaceItems)",
                "CSS_PROP_POSITION(foo, foo, Foo, Position, mFoo, eCSSType_Value, kFooKTable)",
            ],
        )
        errors_bad, _ = vc6.check_diff_text(
            prop_diff,
            ["M\tlayout/style/nsCSSPropList.h"],
            {"layout/style/nsCSSProps.cpp": "// empty\n"}.get,
        )
        self.assertEqual(len(errors_bad), 2, errors_bad)

        good_props = "static const nsCSSProperty gPlaceItemsSubpropTable[] = {};\nstatic const PRInt32 kFooKTable[] = {};\n"
        errors_ok, _ = vc6.check_diff_text(
            prop_diff,
            ["M\tlayout/style/nsCSSPropList.h"],
            {"layout/style/nsCSSProps.cpp": good_props}.get,
        )
        self.assertEqual(errors_ok, [])

    def test_dom_classinfo_sync_check(self) -> None:
        id_diff = make_diff("dom/public/nsIDOMClassInfo.h", ["  eDOMClassInfo_RZShadowRoot_id,"])
        errors_bad, _ = vc6.check_diff_text(
            id_diff,
            ["M\tdom/public/nsIDOMClassInfo.h"],
            {"dom/src/base/nsDOMClassInfo.cpp": "// missing\n"}.get,
        )
        self.assertTrue(any("RZShadowRoot" in e for e in errors_bad), errors_bad)

        good_cpp = "NS_DEFINE_CLASSINFO_DATA_WITH_NAME(RZShadowRoot, ShadowRoot, nsDOMGenericSH, 0)\n"
        errors_ok, _ = vc6.check_diff_text(
            id_diff,
            ["M\tdom/public/nsIDOMClassInfo.h"],
            {"dom/src/base/nsDOMClassInfo.cpp": good_cpp}.get,
        )
        self.assertEqual(errors_ok, [])

    def test_sibling_for_loop_warning_and_nested_ok(self) -> None:
        src = (
            "void f() {\n"
            "  for (PRInt32 i = 0; i < 4; ++i) {\n"
            "    for (PRInt32 j = 0; j < 2; ++j) {}\n"
            "  }\n"
            "  for (PRInt32 i = 0; i < 4; ++i) {}\n"
            "}\n"
        )
        diff = make_diff("layout/generic/test.cpp", src.splitlines())
        errors, warnings = vc6.check_diff_text(diff, ["M\tlayout/generic/test.cpp"], {"layout/generic/test.cpp": src}.get)
        self.assertEqual(errors, [])
        self.assertTrue(any("sibling `for (... i = ...)`" in w for w in warnings), warnings)

    def test_ad_hoc_os_probe_and_monolith_growth_warnings(self) -> None:
        base_lines = ["// existing"] * 2600
        added = ["void f() { GetProcAddress(h, \"Foo\"); }"] + [f"int x{k} = {k};" for k in range(85)]
        full_src = "\n".join(base_lines + added) + "\n"
        diff = make_diff("widget/src/windows/nsWindow.cpp", added, start_line=2601)
        errors, warnings = vc6.check_diff_text(
            diff,
            ["M\twidget/src/windows/nsWindow.cpp"],
            {"widget/src/windows/nsWindow.cpp": full_src}.get,
        )
        self.assertEqual(errors, [])
        self.assertTrue(any("ad-hoc OS probe" in w for w in warnings), warnings)
        self.assertTrue(any("monolith growth" in w for w in warnings), warnings)


if __name__ == "__main__":
    unittest.main()
