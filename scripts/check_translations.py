#!/usr/bin/env python3
"""Check OrbitInk's interface translations: English and French.

lib/I18n/translations/english.yaml is the source of truth. French (FR) must follow it
key for key. The checks, all run by CI:

- only the supported languages have a source file (an upstream sync cannot bring
  another one back);
- each file's identity matches the frozen registry (lib/I18n/languages.json);
- no missing, empty, obsolete or duplicated keys;
- the same printf conversions, line breaks and SD paths as English;
- valid UTF-8 in NFC form, LF line endings, no BOM and no control characters;
- no value left identical to English unless lib/I18n/same-as-english.json allows it;
- no visible CrossInk name (technical paths such as /.crossink stay as they are);
- each translation fits the built-in table (64 KiB) and the downloadable pack
  cache slot (64 KiB);
- no new string literal drawn directly on screen by firmware code;
- unused English keys are reported as warnings.

Run: python3 scripts/check_translations.py [--report]
"""
import argparse
import json
from pathlib import Path
import re
import sys
import unicodedata

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import gen_i18n  # noqa: E402
from generate_language_template import LIMITS  # noqa: E402

TRANSLATIONS = ROOT / "lib/I18n/translations"
ALLOWLIST = ROOT / "lib/I18n/same-as-english.json"
SUPPORTED = {"english.yaml": "EN", "french.yaml": "FR"}
BLOB_LIMIT = 65535
# Paths and file names the firmware really uses; translations must keep them verbatim.
PATH_TOKEN = re.compile(
    r"/\.crossink/(?:languages(?:/fonts)?|hyphenation)|/\.crossink-stats-backup/|"
    r"/crossink-support\.json|\.bak|crash_report\.txt|firmware\.bin|/Read\b|\.bin\b"
)
VISIBLE_CROSSINK = re.compile(r"cross\s*ink", re.IGNORECASE)
# Calls that put text on screen. A literal with a letter in it should be tr(STR_*).
UI_CALL = re.compile(
    r"\b(drawText|drawCenteredText|drawTextInBox|drawHeader|drawSubHeader|drawButtonHints|"
    r"drawSideButtonHints|drawPopup|drawMessage|drawTitle|setTitle|showError|showMessage)\("
    r"[^;]*?\"([^\"]*[A-Za-z][^\"]*)\""
)
# Literals that are not words to translate: units, abbreviations, symbols.
UI_LITERAL_ALLOWED = {"UTC"}
UI_SKIP_DIRS = ("src/simulator/",)


class Report:
    def __init__(self):
        self.errors = []
        self.warnings = []

    def error(self, where, message):
        self.errors.append(f"{where}: {message}")

    def warn(self, where, message):
        self.warnings.append(f"{where}: {message}")


def raw_keys(path):
    keys = []
    for line in path.read_text(encoding="utf-8").splitlines():
        match = re.match(r"^([A-Za-z_][A-Za-z0-9_]*):", line)
        if match:
            keys.append(match.group(1))
    return keys


def check_encoding(path, report):
    data = path.read_bytes()
    where = path.name
    if data.startswith(b"\xef\xbb\xbf"):
        report.error(where, "starts with a UTF-8 byte order mark")
    if b"\r" in data:
        report.error(where, "uses CR or CRLF line endings")
    try:
        text = data.decode("utf-8")
    except UnicodeDecodeError as exc:
        report.error(where, f"is not valid UTF-8 ({exc})")
        return False
    if unicodedata.normalize("NFC", text) != text:
        report.error(where, "is not in Unicode NFC form")
    for number, line in enumerate(text.splitlines(), 1):
        if any(ord(c) < 32 and c != "\t" for c in line):
            report.error(f"{where}:{number}", "contains a control character")
    return True


def load(path, report):
    """Parse one source, reporting duplicate keys and parse errors instead of raising."""
    seen = set()
    for key in raw_keys(path):
        if key in seen:
            report.error(path.name, f"duplicate key {key}")
        seen.add(key)
    try:
        return gen_i18n.parse_yaml_file(str(path))
    except ValueError as exc:
        report.error(path.name, str(exc).replace(str(path.parent) + "/", ""))
        return None


def cache_bytes(entries, english, data):
    """Bytes a translation takes in the 64 KiB pack cache slot (generate_language_template)."""
    used = LIMITS["cacheHeaderBytes"]
    for key in entries:
        value = data.get(key, "")
        if value and value != english[key]:
            used += LIMITS["cacheRecordBytes"] + len(value.encode("utf-8")) + 1
    return used


def check_sources(report, sizes):
    files = sorted(TRANSLATIONS.glob("*.yaml"))
    names = {path.name for path in files}
    for name in sorted(names - SUPPORTED.keys()):
        report.error(name, "OrbitInk supports English and French only; "
                           "remove this file (see docs/development/localization-policy.md)")
    for name in sorted(SUPPORTED.keys() - names):
        report.error(name, "missing translation source")
    registry = dict(gen_i18n.known_languages())
    english_path = TRANSLATIONS / "english.yaml"
    if not english_path.exists() or not check_encoding(english_path, report):
        return None
    english = load(english_path, report)
    if english is None:
        return None
    keys = [key for key in english if key.startswith("STR_")]
    active = gen_i18n.find_used_string_keys([str(ROOT / "src"), str(ROOT / "lib")])
    active_keys = [key for key in keys if key in active]
    allowlist = json.loads(ALLOWLIST.read_text(encoding="utf-8"))
    for name, code in SUPPORTED.items():
        path = TRANSLATIONS / name
        if not path.exists() or not check_encoding(path, report):
            continue
        data = load(path, report)
        if data is None:
            continue
        if data.get("_language_code") != code or data.get("_language_name") != registry.get(code):
            report.error(name, f"identity must be {code} / {registry.get(code)!r} as in languages.json")
        for key, value in data.items():
            if VISIBLE_CROSSINK.search(PATH_TOKEN.sub("", value)):
                report.error(f"{name} {key}", f"visible CrossInk name: {value!r}")
        if code == "EN":
            continue
        for key in data:
            if key.startswith("STR_") and key not in english:
                report.error(name, f"obsolete key {key} (absent from English)")
        allowed = set(allowlist.get(code, []))
        for key in sorted(allowed - set(keys)):
            report.error(ALLOWLIST.name, f"{code} lists unknown key {key}")
        for key in keys:
            source = english[key]
            value = data.get(key)
            where = f"{name} {key}"
            if value is None:
                report.error(where, "missing translation")
                continue
            if not value.strip():
                report.error(where, "empty translation")
                continue
            # Only *_FORMAT and FORMAT_KEYS strings reach printf; others show "%" as text.
            if key.endswith("_FORMAT") or key in gen_i18n.FORMAT_KEYS:
                if gen_i18n.format_signature(source) != gen_i18n.format_signature(value):
                    report.error(where, f"printf conversions differ from English: {source!r} -> {value!r}")
            if source.count("\n") != value.count("\n"):
                report.error(where, "line breaks differ from English")
            for token in PATH_TOKEN.findall(source):
                if token not in value:
                    report.error(where, f"must keep the path {token!r}")
            if value == source and key not in allowed:
                report.error(where, f"still in English ({value!r}); translate it or add it to {ALLOWLIST.name}")
            elif value != source and key in allowed:
                report.error(ALLOWLIST.name, f"{code} {key} is translated now; remove it from the list")
        blob = sum(len(data[k].encode("utf-8")) + 1 for k in active_keys if data.get(k) and data[k] != english[k])
        pack = cache_bytes(active_keys, english, data)
        sizes.append((code, blob, pack))
        if blob > BLOB_LIMIT:
            report.error(name, f"built-in table {blob} B exceeds {BLOB_LIMIT} B")
        if pack > LIMITS["cacheBytes"]:
            report.error(name, f"pack cache {pack} B exceeds {LIMITS['cacheBytes']} B")
    for key in keys:
        if key not in active:
            report.warn("english.yaml", f"unused key {key}")
    return english


def check_hardcoded_ui(report):
    for path in sorted((ROOT / "src").rglob("*.cpp")):
        relative = path.relative_to(ROOT).as_posix()
        if relative.startswith(UI_SKIP_DIRS):
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
            if "LOG_" in line:
                continue
            for match in UI_CALL.finditer(line):
                literal = match.group(2)
                if literal.strip() not in UI_LITERAL_ALLOWED:
                    report.error(f"{relative}:{number}", f"text drawn without tr(): {literal!r}")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--report", action="store_true", help="also print sizes and warnings")
    args = parser.parse_args()
    report, sizes = Report(), []
    check_sources(report, sizes)
    check_hardcoded_ui(report)
    github = bool(__import__("os").environ.get("GITHUB_ACTIONS"))
    for warning in report.warnings:
        print(("::warning::" if github else "warning: ") + warning)
    if args.report or github:
        for code, blob, pack in sizes:
            print(f"{code}: built-in table {blob}/{BLOB_LIMIT} B, pack cache {pack}/{LIMITS['cacheBytes']} B")
    for error in report.errors:
        print(("::error::" if github else "error: ") + error)
    if report.errors:
        print(f"{len(report.errors)} translation error(s)")
        return 1
    print("Translations OK: English and French are complete and consistent")
    return 0


if __name__ == "__main__":
    sys.exit(main())
