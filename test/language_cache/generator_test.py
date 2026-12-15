#!/usr/bin/env python3
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

root = Path(sys.argv[1]).resolve()
spec = importlib.util.spec_from_file_location("generator", root / "scripts/gen_i18n.py")
generator = importlib.util.module_from_spec(spec)
spec.loader.exec_module(generator)
with tempfile.TemporaryDirectory(prefix="crossink-language-generator-") as temporary:
    base = Path(temporary)
    (base / "english.yaml").write_bytes((root / "lib/I18n/translations/english.yaml").read_bytes())
    (base / "broken-community.yaml").write_text("this is not valid YAML")
    languages, names, keys, _, _ = generator.load_translations(str(base), builtin={"EN"})
    assert languages == [item[0] for item in generator.known_languages()]
    assert names[0] == "English" and "STR_SETTINGS_TITLE" in keys
    for key in ("STR_HOLD_FOR_KEYBOARD", "STR_LIBRARY_SCAN_COUNT", "STR_LIBRARY_FILES_COUNT",
                "STR_STATS_UPLOAD_COUNTS", "STR_FOLDER_SYNC_COUNTS"):
        assert key in generator.FORMAT_KEYS
    # The generator runs with and without --strip-unused.
    generated = base / "generated"
    generated.mkdir()
    for flags in ([], ["--strip-unused"]):
        subprocess.run([sys.executable, str(root / "scripts/gen_i18n.py"), str(base), str(generated),
                        "--src-dirs", str(root / "src"), str(root / "lib"), *flags],
                       check=True, capture_output=True)
        cpp = (generated / "I18nStrings.cpp").read_text()
        assert "STRINGS_EN_DATA" in cpp
    compatibility = generator.known_languages()
    assert compatibility[0] == ["EN", "English"]
    assert dict(compatibility)["PT"] == "Português (Brasil)"
    assert dict(compatibility)["PT2"] == "Português (Portugal)"
    assert dict(compatibility)["SI"] == "Slovenščina"
    for name in ["first.zip", "second.zip"]:
        subprocess.run([sys.executable, str(root / "scripts/package_hyphenation_release.py"), "--version", "test",
                        "--output", str(base / name)], check=True, capture_output=True)
    assert (base / "first.zip").read_bytes() == (base / "second.zip").read_bytes()
    with zipfile.ZipFile(base / "first.zip") as archive:
        names = archive.namelist()
        # Interface languages are built in: the release ZIP carries hyphenation packs only.
        # Under the data folder, only hyphenation packs (no settings, no language fonts).
        assert all(n.startswith(".orbitink/hyphenation/") for n in names if n.startswith(".orbitink/"))
        assert not any(n.endswith(".yaml") for n in names)
        assert any(n.startswith(".orbitink/hyphenation/") for n in names)
        assert json.loads(archive.read("manifest.json"))["firmware"] == "test"
print("Generator and packaging passed: English-only dependency, legacy identities, and reproducible hyphenation archive")
