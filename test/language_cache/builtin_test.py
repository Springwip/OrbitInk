#!/usr/bin/env python3
"""Compile actual I18n with default, subset and all built-in tables."""
import importlib.util
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

root = Path(sys.argv[1]).resolve()
spec = importlib.util.spec_from_file_location("generator", root / "scripts/gen_i18n.py")
generator = importlib.util.module_from_spec(spec)
spec.loader.exec_module(generator)
identities = generator.known_languages()
codes = [item[0] for item in identities]
sources = root / "lib/I18n/translations"
assert generator.parse_builtin_langs("es,FR", codes) == {"EN", "ES", "FR"}
assert generator.parse_builtin_langs("all", codes) is None
try:
    generator.parse_builtin_langs("en,typo", codes)
except ValueError:
    pass
else:
    raise AssertionError("Unknown language must fail")

with tempfile.TemporaryDirectory(prefix="crossink-builtins-") as temporary:
    base = Path(temporary)
    for setting, expected in [(None, ["EN"]), ("fr", ["EN", "FR"]), ("all", codes)]:
        build = base / (setting or "default")
        build.mkdir()
        command = [sys.executable, str(root / "scripts/gen_i18n.py"), str(sources), str(build),
                   "--strip-unused", "--src-dirs", str(root / "src"), str(root / "lib")]
        if setting is not None:
            command += ["--builtin-langs", setting]
        subprocess.run(command, check=True, capture_output=True)
        binary = build / "i18n"
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", "-DSIMULATOR", "-Wall", "-Wextra", "-Werror",
                        *["-I" + str(p) for p in [root / "test/language_cache/stubs", build, root / "lib/I18n"]],
                        str(root / "test/language_cache/I18nBuiltinTool.cpp"), str(root / "lib/I18n/I18n.cpp"),
                        str(build / "I18nStrings.cpp"), "-o", str(binary)],
                       check=True, capture_output=True)

        def boot(code):
            result = subprocess.run([str(binary), code], text=True, capture_output=True)
            assert result.returncode == 0, (setting, code, result.stdout, result.stderr)
            return result.stdout.strip().split("|")

        french = generator.parse_yaml_file(str(sources / "french.yaml"))
        for code in expected:
            assert boot(code)[0] == code, (setting, code)
        assert boot("FR")[2] == (french["STR_SETTINGS_TITLE"] if "FR" in expected else "Settings")
        if "AR" in expected:
            assert boot("AR")[1] == "1" and boot("HE")[1] == "1"
        if "DE" not in expected:
            assert boot("DE") == ["EN", "0", "Settings"], "A language that is not built in starts in English"

    # Invalid options must fail the CLI, not quietly produce English-only output.
    result = subprocess.run(command[:-2] + ["--builtin-langs", "NOT-A-LANGUAGE"], capture_output=True)
    assert result.returncode != 0
    selected_sources = base / "selected-sources"
    selected_sources.mkdir()
    shutil.copy2(sources / "english.yaml", selected_sources)
    shutil.copy2(sources / "french.yaml", selected_sources)
    (selected_sources / "unselected.yaml").write_text('not a valid yaml file')
    (selected_sources / "omitted-hebrew.yaml").write_bytes(b'_language_code: "HE"\nSTR_SETTINGS_TITLE: "\xff"\n')
    generator.load_translations(str(selected_sources), builtin={"EN", "FR"})
    shutil.copy2(selected_sources / "french.yaml", selected_sources / "french-copy.yaml")
    try:
        generator.load_translations(str(selected_sources), builtin={"EN", "FR"})
    except ValueError as error:
        assert "Duplicate" in str(error)
    else:
        raise AssertionError("Duplicate selected identity must fail")
    (selected_sources / "french-copy.yaml").unlink()
    (selected_sources / "french.yaml").unlink()
    try:
        generator.load_translations(str(selected_sources), builtin={"EN", "FR"})
    except ValueError as error:
        assert "Missing" in str(error)
    else:
        raise AssertionError("Missing selected identity must fail")
print("Builtin matrix passed: default EN, explicit subset, all registered languages, invalid config, fallback to English")
