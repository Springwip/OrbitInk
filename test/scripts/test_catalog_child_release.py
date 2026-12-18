#!/usr/bin/env python3
"""Guards L1 SESS-2: the BookOrbit catalog screen keeps one https connection while it is
visible and drops it from loop() once idle. loop() does not run while a child screen
(keyboard, Wi-Fi, settings, actions, confirmation) is on top, so every child must open
through startChild(), which releases the connection first."""
import pathlib
import re
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = ROOT / "src/activities/browser/bookorbit/BookOrbitCatalogBrowserActivity.cpp"


def body_of(text: str, signature: str) -> str:
    start = text.index(signature)
    depth = 0
    for i in range(text.index("{", start), len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[start:i + 1]
    raise AssertionError(f"unterminated body for {signature}")


class CatalogChildReleaseTest(unittest.TestCase):
    def setUp(self):
        self.text = SOURCE.read_text(encoding="utf-8")
        self.helper = body_of(self.text, "void BookOrbitCatalogBrowserActivity::startChild(")

    def test_helper_releases_before_starting(self):
        release = self.helper.find("BookOrbitCatalogClient::releaseConnection();")
        start = self.helper.find("startActivityForResult(")
        self.assertGreaterEqual(release, 0, "startChild must release the kept connection")
        self.assertGreater(start, release, "the release must come before the child starts")

    def test_no_child_bypasses_the_helper(self):
        rest = self.text.replace(self.helper, "")
        direct = [m.start() for m in re.finditer(r"\bstartActivityForResult\s*\(", rest)]
        lines = [rest.count("\n", 0, pos) + 1 for pos in direct]
        self.assertEqual(direct, [], f"direct startActivityForResult outside startChild near lines {lines}")

    def test_children_still_open(self):
        self.assertGreaterEqual(len(re.findall(r"\bstartChild\s*\(", self.text)) - 1, 5)


if __name__ == "__main__":
    sys.exit(0 if unittest.main(exit=False).result.wasSuccessful() else 1)
