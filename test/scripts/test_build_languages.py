#!/usr/bin/env python3
"""The languages to download: what goes in a file, what stays out and what stays for older versions."""
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
import build_languages as builder  # noqa: E402
from gen_i18n import text_id  # noqa: E402


class BuildLanguagesTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="orbitink-languages-")
        base = Path(self.temporary.name)
        self.saved = builder.ENGLISH, builder.SOURCES, builder.TRANSLATED_FROM
        builder.ENGLISH, builder.SOURCES = base / "english.yaml", base / "sources"
        builder.TRANSLATED_FROM = builder.SOURCES / "translated-from.json"
        builder.SOURCES.mkdir()
        self.output = base / "output"
        self.output.mkdir()
        self.english('STR_A: "Today"\nSTR_B: "Don\'t"\n')
        (builder.SOURCES / "italian.yaml").write_text(
            '_language_name: "Italiano"\n_language_code: "IT"\nSTR_A: "Oggi"\nSTR_B: "L\'altro"\n', encoding="utf-8")
        self.accept()

    def tearDown(self):
        builder.ENGLISH, builder.SOURCES, builder.TRANSLATED_FROM = self.saved
        self.temporary.cleanup()

    def english(self, text):
        builder.ENGLISH.write_text('_language_code: "EN"\n' + text, encoding="utf-8")

    def accept(self):
        ids = {key: f"{value:08x}" for key, value in builder.read_english().items()}
        builder.TRANSLATED_FROM.write_text(json.dumps(ids), encoding="utf-8")

    def built(self):
        builder.build(self.output)
        return builder.unpack((self.output / "it.lang").read_bytes())

    def test_file_and_list(self):
        texts = self.built()
        # Curly apostrophes on both sides, as on the screens.
        self.assertEqual(texts, {text_id("STR_A", "Today"): "Oggi", text_id("STR_B", "Don\u2019t"): "L\u2019altro"})
        data = (self.output / "it.lang").read_bytes()
        self.assertEqual(json.loads((self.output / "languages.json").read_text(encoding="utf-8")), {
            "version": 1, "languages": [{"name": "it", "label": "Italiano", "size": len(data),
                                         "sha256": hashlib.sha256(data).hexdigest()}]})
        self.built()
        self.assertEqual((self.output / "it.lang").read_bytes(), data)

    def test_changed_english_waits_for_its_translation(self):
        self.built()
        self.english('STR_A: "This day"\nSTR_B: "Don\'t"\n')
        texts = self.built()
        self.assertNotIn(text_id("STR_A", "This day"), texts)
        self.assertEqual(texts[text_id("STR_A", "Today")], "Oggi")  # for the older firmwares
        self.accept()
        self.assertEqual(self.built()[text_id("STR_A", "This day")], "Oggi")

    def test_damaged_file_and_size_limit(self):
        self.built()
        path = self.output / "it.lang"
        path.write_bytes(path.read_bytes()[:-1] + b"x")
        with self.assertRaises(ValueError):
            builder.build(self.output)
        with self.assertRaises(ValueError):
            builder.pack({1: "x" * builder.MAX_TEXT_BYTES})


if __name__ == "__main__":
    unittest.main()
