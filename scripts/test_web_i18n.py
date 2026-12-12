"""Check the French portal dictionary (web/i18n/fr.json) against the portal sources.

English is the pages themselves; the browser runtime (web/assets/i18n.js) replaces every
text it finds in the dictionary, either exactly or through a "{}" pattern. This test keeps
the dictionary complete: every visible HTML text and label of the shared template and the
pages, and every literal message that page scripts show (dialogs, toasts, status lines),
must translate. It mirrors the runtime's matching rules.
"""
import json
import re
import unittest
from html.parser import HTMLParser
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
DICT = json.loads((WEB / "i18n" / "fr.json").read_text(encoding="utf-8"))
PATTERNS = [(re.compile("^" + "([\\s\\S]+?)".join(re.escape(p) for p in k.split("{}")) + "$"), v)
            for k, v in DICT.items() if "{}" in k]
LABELS = ("placeholder", "title", "aria-label", "alt")
SKIP_TAGS = {"script", "style", "textarea", "code", "pre"}
# Texts identical in both languages or not language (brand, units, technical names).
SAME = {"ORBITINK", "OrbitInk", "EN", "FR", "OK", "Wi-Fi", "EPUB", "VCOM", "BookOrbit", "KOReader",
        "OPDS", "SSID", "URL", "JPEG", "PNG", "TXT", "XTC", "Menu", "Type", "Actions", "Auto",
        "Normal", "Date", "Portrait", "Orientation", "Images", "Total", "Version", "Calibre"}


def translate(text):
    key = " ".join(text.split())
    if key in DICT:
        return DICT[key]
    for regex, value in PATTERNS:
        match = regex.match(key)
        if match:
            parts = iter(match.groups())

            def capture(_):
                part = next(parts)
                return translate(part) or part

            return re.sub(r"\{\}", capture, value)
    return None


def needs_translation(text):
    text = " ".join(text.split())
    return bool(re.search(r"[A-Za-z]{2}", text)) and text not in SAME and "{{" not in text


class Visible(HTMLParser):
    """Collects the texts and labels the runtime would translate."""

    def __init__(self):
        super().__init__()
        self.stack = []
        self.texts = []

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        skipped = (self.stack and self.stack[-1]) or tag in SKIP_TAGS or attrs.get("translate") == "no"
        if tag not in ("br", "img", "input", "meta", "link", "hr", "source"):
            self.stack.append(bool(skipped))
        if skipped:
            return
        for name in LABELS:
            if attrs.get(name):
                self.texts.append(attrs[name])
        if tag == "input" and attrs.get("type") in ("button", "submit") and attrs.get("value"):
            self.texts.append(attrs["value"])

    def handle_endtag(self, tag):
        if tag not in ("br", "img", "input", "meta", "link", "hr", "source") and self.stack:
            self.stack.pop()

    def handle_data(self, data):
        if not (self.stack and self.stack[-1]) and data.strip():
            self.texts.append(data)


# Literal messages page scripts pass to the portal's message helpers or native dialogs.
MESSAGE_CALL = re.compile(
    r"(?:\b(?:showWebAlert|showWebConfirm|showWebPrompt|showWebToast|showMessage|showNotification|diagnosticsRow|"
    r"alert|confirm|prompt|Error)\(|\.(?:textContent|innerText)\s*=)"
    r"\s*(['\"])((?:(?!\1)[^\\\n]|\\.)*)\1\s*[,);]")


class WebI18nTest(unittest.TestCase):
    def test_dictionary_entries_are_well_formed(self):
        for key, value in DICT.items():
            self.assertTrue(value.strip(), f"empty French text for {key!r}")
            self.assertEqual(key.count("{}"), value.count("{}"), f"placeholder count differs: {key!r}")
            self.assertEqual(key, " ".join(key.split()), f"key must be whitespace-normalised: {key!r}")
        self.assertEqual(list(DICT)[-1], "{}, {}", "the generic list pattern must stay last")

    def test_every_visible_html_text_translates(self):
        sources = [WEB / "templates" / "base.html", *sorted((WEB / "pages").glob("*.html"))]
        missing = []
        for path in sources:
            html = re.sub(r"\{\{\s*\w+\s*\}\}", "", path.read_text(encoding="utf-8"))
            parser = Visible()
            parser.feed(html)
            for text in parser.texts:
                if needs_translation(text) and translate(text) is None:
                    missing.append(f"{path.name}: {' '.join(text.split())}")
        self.assertFalse(missing, "untranslated portal texts:\n" + "\n".join(sorted(set(missing))))

    def test_script_messages_translate(self):
        missing = []
        for path in [*sorted((WEB / "pages").glob("*.js")), WEB / "assets" / "plugin-host.js"]:
            for match in MESSAGE_CALL.finditer(path.read_text(encoding="utf-8")):
                text = match.group(2).replace("\\'", "'").replace('\\"', '"')
                if needs_translation(text) and translate(text) is None:
                    missing.append(f"{path.name}: {text}")
        self.assertFalse(missing, "untranslated script messages:\n" + "\n".join(sorted(set(missing))))

    def test_patterns_translate_their_values(self):
        self.assertEqual(translate("4 folders, 1 file, 0 B"), "4 dossiers, 1 fichier, 0 o")
        self.assertEqual(translate("Library / files"), DICT["Library / files"])


if __name__ == "__main__":
    unittest.main()
