#!/usr/bin/env python3
"""Tests for scripts/check_dependencies.py. No network."""

import io
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))

import check_dependencies as check  # noqa: E402

PLATFORMIO = """[base]
platform = https://example.org/releases/1.2/platform.zip
lib_deps =
  ; a comment
  Icons=symlink://sdk/Icons
  someone/Parser @ ^1.0.0
[env:a]
lib_deps =
  ${base.lib_deps}
  https://example.org/Decoder.git#abc123
build_flags =
  -DNOT_A_LIBRARY
"""
INVENTORY = [
    {"name": "platform", "pin": {"platformio.ini": "releases/1.2/platform.zip"}},
    {"name": "Parser", "version": "1.0.0", "pin": {"platformio.ini": "someone/Parser @ 1.0.0"}},
    {"name": "Decoder", "version": "abc123", "pin": {"platformio.ini": "Decoder.git#abc123"}},
    {"name": "copied", "version": "3", "path": "lib/copied", "pin": {"lib/copied/library.json": '"3"'}},
]


class InventoryTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        subprocess.run(["git", "init", "-q", self.root], check=True)
        self.write("platformio.ini", PLATFORMIO)
        self.write("lib/copied/library.json", '{"version": "3"}')

    def write(self, name, text):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")

    def assert_one_problem(self, words, inventory=INVENTORY):
        found = check.problems(self.root, inventory)
        self.assertEqual(len(found), 1, found)
        self.assertIn(words, found[0])

    def test_lib_deps(self):
        self.assertEqual(check.external_dependencies(PLATFORMIO),
                         ["https://example.org/releases/1.2/platform.zip", "someone/Parser @ ^1.0.0",
                          "https://example.org/Decoder.git#abc123"])

    def test_complete(self):
        self.assertEqual(check.problems(self.root, INVENTORY), [])

    def test_new_library(self):
        self.write("platformio.ini", PLATFORMIO.replace("  someone", "  someone/Other @ 2.0.0\n  someone"))
        self.assert_one_problem("someone/Other @ 2.0.0")

    def test_version_changed_without_the_inventory(self):
        self.write("lib/copied/library.json", '{"version": "4"}')
        self.assert_one_problem("copied: lib/copied/library.json")

    def test_copied_code_not_listed(self):
        self.write("lib/other/LICENSE", "MIT")
        self.assert_one_problem("lib/other is not in the inventory")
        (self.root / "lib/other/LICENSE").unlink()
        self.write("src/web/tool.min.js", "")
        self.assert_one_problem("src/web/tool.min.js is not in the inventory")

    def test_submodule_moved(self):
        old, new = "1" * 40, "2" * 40
        inventory = [*INVENTORY, {"name": "kit", "version": old, "path": "kit"}]
        for sha in (old, new):
            subprocess.run(["git", "update-index", "--add", "--cacheinfo", f"160000,{sha},kit"], cwd=self.root,
                           check=True)
            if sha == old:
                self.assertEqual(check.problems(self.root, inventory), [])
        self.assert_one_problem(f"kit: the submodule is at {new}", inventory)


class AdvisoriesTest(unittest.TestCase):
    def test_a_verdict_counts_for_every_name_of_an_advisory(self):
        advisories = [{"id": "OSV-1", "aliases": ["CVE-1"]}, {"id": "CVE-1", "aliases": []},
                      {"id": "CVE-2", "aliases": []}, {"id": "OSV-2", "aliases": ["CVE-2"]}]
        self.assertEqual([a["id"] for a in check.unread(advisories, {})], ["OSV-1", "CVE-2"])
        known = {"CVE-1": {"status": "fixed"}, "CVE-2": {"status": "new"}}
        self.assertEqual([a["id"] for a in check.unread(advisories, known)], ["CVE-2"])

    def test_changelog_after_our_version(self):
        changelog = "Log\n= Kit 1.3 branch released x\nSecurity\n   * Fix a\n     thing. CVE-2026-1.\n" \
            "   * No number.\n   * Two. CVE-2026-12, CVE-2026-13\n\n= Kit 1.2 branch released y\n   * Old. CVE-2025-9\n"
        component = {"name": "Kit", "version": "1.2", "changelog": "url"}
        with mock.patch("urllib.request.urlopen", side_effect=lambda *_, **__: io.BytesIO(changelog.encode())):
            found = check.changelog_advisories(component)
            self.assertEqual([a["id"] for a in found], ["CVE-2026-1", "CVE-2026-12", "CVE-2026-13"])
            self.assertEqual(found[0]["text"].split(), "* Fix a thing. CVE-2026-1.".split())
            with self.assertRaises(ValueError):
                check.changelog_advisories({**component, "version": "9.9"})

    def test_what_was_not_read_comes_back(self):
        with tempfile.TemporaryDirectory() as folder:
            state = Path(folder) / "state.json"
            inventory = [{"name": "Parser", "git": "url", "since": "a"}]
            answers = [("b", ["b fix"]), ("b", []), ("c", ["c fix"])]
            with mock.patch.object(check, "new_commits", side_effect=answers), \
                    mock.patch.object(check, "tools", return_value=[]), mock.patch("builtins.print"):
                for expected in (["b fix"], ["b fix"], ["c fix", "b fix"]):
                    self.assertEqual(check.report_advisories(inventory, state, True), 1)
                    self.assertEqual(json.loads(state.read_text())["commits"]["Parser"], expected)

    def test_a_silent_source_is_not_a_success(self):
        with tempfile.TemporaryDirectory() as folder, mock.patch.object(check, "tools", return_value=[]), \
                mock.patch.object(check, "fetch", side_effect=OSError("down")), mock.patch("builtins.print"):
            inventory = [{"name": "Parser", "osv": {"commit": "a"}}]
            self.assertEqual(check.report_advisories(inventory, Path(folder) / "state.json", False), 2)

    def test_never_in_a_public_log_nor_in_the_repository(self):
        script = [sys.executable, ROOT / "scripts/check_dependencies.py", "--advisories", "--state"]
        environment = {k: v for k, v in os.environ.items() if k != "GITHUB_ACTIONS"}
        for state, extra in (("/nowhere/state.json", {"GITHUB_ACTIONS": "true"}), (ROOT / "state.json", {})):
            run = subprocess.run([*script, state], env={**environment, **extra}, capture_output=True, text=True)
            self.assertEqual(run.returncode, 2)
            self.assertIn("error: --advisories", run.stderr)


if __name__ == "__main__":
    unittest.main()
