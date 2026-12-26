#!/usr/bin/env python3
"""The translation checker must pass on the repository and catch each kind of defect."""
import json
from pathlib import Path
import re
import shutil
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
import check_translations as checker  # noqa: E402


class CheckTranslationsTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="orbitink-translations-")
        self.directory = Path(self.temporary.name) / "translations"
        shutil.copytree(checker.TRANSLATIONS, self.directory)
        self.allowlist = Path(self.temporary.name) / "same-as-english.json"
        shutil.copy2(checker.ALLOWLIST, self.allowlist)
        self.downloadable = Path(self.temporary.name) / "downloadable"
        shutil.copytree(checker.DOWNLOADABLE, self.downloadable)
        self.saved = checker.TRANSLATIONS, checker.ALLOWLIST, checker.DOWNLOADABLE
        checker.TRANSLATIONS, checker.ALLOWLIST, checker.DOWNLOADABLE = self.directory, self.allowlist, self.downloadable

    def tearDown(self):
        checker.TRANSLATIONS, checker.ALLOWLIST, checker.DOWNLOADABLE = self.saved
        self.temporary.cleanup()

    def errors(self):
        report, sizes = checker.Report(), []
        checker.check_sources(report, sizes)
        return "\n".join(report.errors)

    def edit(self, name, old, new):
        path = self.directory / name
        text = path.read_text(encoding="utf-8")
        self.assertIn(old, text)
        path.write_text(text.replace(old, new, 1), encoding="utf-8")

    def test_repository_is_clean(self):
        self.assertEqual(self.errors(), "")
        report = checker.Report()
        checker.check_hardcoded_ui(report)
        self.assertEqual(report.errors, [])

    def test_extra_language_is_refused(self):
        (self.directory / "portuguese-PT.yaml").write_text('_language_code: "PT2"\n', encoding="utf-8")
        self.assertIn("portuguese-PT.yaml: OrbitInk supports", self.errors())

    def test_missing_duplicate_and_obsolete_keys(self):
        self.edit("french.yaml", 'STR_BROWSE_FILES: "Parcourir les fichiers"\n', "")
        self.edit("french.yaml", "STR_MENU:", 'STR_GONE: "x"\nSTR_MENU:')
        errors = self.errors()
        self.assertIn("french.yaml STR_BROWSE_FILES: missing translation", errors)
        self.assertIn("obsolete key STR_GONE", errors)
        self.edit("english.yaml", "STR_MENU:", 'STR_MENU: "Menu"\nSTR_MENU:')
        self.assertIn("english.yaml: duplicate key STR_MENU", self.errors())

    def test_printf_paths_and_encoding(self):
        self.edit("french.yaml", "STR_SYNC_PAGE_FORMAT: \"Page %d\"", "STR_SYNC_PAGE_FORMAT: \"Page %s\"")
        self.edit("french.yaml", "/.orbitink/hyphenation", "/hyphenation")
        path = self.directory / "english.yaml"
        path.write_bytes(path.read_bytes().replace(b"\n", b"\r\n", 1))
        errors = self.errors()
        self.assertIn("STR_SYNC_PAGE_FORMAT: printf conversions differ", errors)
        self.assertIn("must keep the path '/.orbitink/hyphenation'", errors)
        self.assertIn("CR or CRLF", errors)

    def test_residual_english_and_crossink_name(self):
        self.edit("french.yaml", 'STR_BROWSE_FILES: "Parcourir les fichiers"', 'STR_BROWSE_FILES: "Browse Files"')
        self.edit("french.yaml", "OrbitInk n'a pas pu lire", "CrossInk n'a pas pu lire")
        allowed = json.loads(self.allowlist.read_text(encoding="utf-8"))
        allowed["FR"].remove("STR_MENU")
        allowed["FR"].append("STR_NO_SUCH_KEY")
        self.allowlist.write_text(json.dumps(allowed), encoding="utf-8")
        errors = self.errors()
        self.assertIn("STR_BROWSE_FILES: still in English", errors)
        self.assertIn("STR_MENU: still in English", errors)
        self.assertIn("FR lists unknown key STR_NO_SUCH_KEY", errors)
        self.assertIn("visible CrossInk name", errors)

    def test_french_space_before_colon_must_not_break(self):
        self.edit("french.yaml", 'STR_NOTE: "Remarque\u00a0:"', 'STR_NOTE: "Remarque :"')
        self.assertIn("STR_NOTE: plain space before : ; ! or ? (use U+00A0)", self.errors())

    def test_pack_size_limit(self):
        self.edit("french.yaml", 'STR_BROWSE_FILES: "Parcourir les fichiers"', 'STR_BROWSE_FILES: "' + "é" * 40000 + '"')
        errors = self.errors()
        self.assertIn("built-in table", errors)

    def test_languages_to_download(self):
        english = checker.check_sources(checker.Report(), [])

        def check():
            report = checker.Report()
            checker.check_downloadable(report, english)
            return "\n".join(report.errors), "\n".join(report.warnings)

        self.assertEqual(check()[0], "")
        path = self.downloadable / "german.yaml"
        text = path.read_text(encoding="utf-8")
        text = text.replace('STR_SYNC_PAGE_FORMAT: "Seite %d"', 'STR_SYNC_PAGE_FORMAT: "Seite %s"')
        text = re.sub('STR_BROWSE_FILES: ".*"', 'STR_BROWSE_FILES: "Pliki są"', text)
        text = re.sub('STR_BOOTING: ".*"\n', "", text)
        path.write_text(text + 'STR_GONE: "x"\n', encoding="utf-8")
        errors, warnings = check()
        self.assertIn("german.yaml STR_SYNC_PAGE_FORMAT: printf conversions differ", errors)
        self.assertIn("german.yaml STR_BROWSE_FILES: has a character", errors)
        self.assertIn("german.yaml: obsolete key STR_GONE", errors)
        self.assertIn("1 text(s) to translate, in English on the reader: STR_BOOTING", warnings)


if __name__ == "__main__":
    unittest.main()
