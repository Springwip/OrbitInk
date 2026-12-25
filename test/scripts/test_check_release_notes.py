#!/usr/bin/env python3
"""Tests for scripts/check_release_notes.py."""

import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))

import check_release_notes as check  # noqa: E402


class ReleaseNotesTest(unittest.TestCase):
    def test_development(self):
        self.assertIsNone(check.problem("2.1.0-beta.7", "2.1.0-beta.6", None))
        self.assertIsNone(check.problem("2.1.0-beta.7", "2.1.0-beta.7", None))
        self.assertIsNone(check.problem("2.1.0-rc.1", "2.1.0", None))
        self.assertIsNotNone(check.problem("0.1.0-beta.2", "2.1.0-beta.6", None))
        self.assertIsNotNone(check.problem("2.1.0-beta.9", "2.1.0-beta.10", None))
        self.assertIsNotNone(check.problem("2.1.0-beta.9", "2.1.0-rc.1", None))

    def test_release(self):
        self.assertIsNone(check.problem("2.1.0-beta.7", "2.1.0-beta.6", "2.1.0-beta.7"))
        self.assertIsNotNone(check.problem("2.1.0-beta.7", "2.1.0-beta.6", "2.1.0-beta.8"))
        self.assertIsNotNone(check.problem("2.1.0-beta.8", "2.1.0-beta.6", "2.1.0-beta.7"))
        # The final version is built from its candidate's commit.
        self.assertIsNone(check.problem("2.1.0-rc.2", "2.1.0-rc.2", "2.1.0"))
        self.assertIsNotNone(check.problem("2.1.0-beta.9", "2.1.0-rc.2", "2.1.0"))
        self.assertIsNotNone(check.problem("2.1.0-rc.2", "2.1.0-rc.2", "2.1.1"))

    def test_current_numbering_follows_the_first(self):
        # 1.0.0-rc.1 comes after the 2.1.0 betas, though its digits are smaller.
        self.assertIsNotNone(check.problem("2.1.0-beta.10", "1.0.0-rc.1", None))
        self.assertIsNone(check.problem("1.0.0-rc.1", "2.1.0-beta.10", None))
        self.assertIsNotNone(check.problem("2.1.0-beta.10", "2.1.0-beta.10", "1.0.0-rc.1"))
        self.assertIsNone(check.problem("1.0.0-rc.2", "1.0.0-rc.2", "1.0.0"))
        self.assertIsNotNone(check.problem("1.0.0", "2.0.0-rc.1", None))
        self.assertLess(check.parse("0.3.1"), check.parse("2.1.0-beta.3"))
        self.assertLess(check.parse("2.1.0-rc.1"), check.parse("1.0.0-rc.1"))
        self.assertLess(check.parse("2.0.0"), check.parse("2.1.0"))

    def test_invalid_version(self):
        with self.assertRaises(ValueError):
            check.parse("v2.1")

    def test_repository(self):
        self.assertIsNone(check.problem(check.notes_version(ROOT), check.project_version(ROOT), None))


if __name__ == "__main__":
    unittest.main()
