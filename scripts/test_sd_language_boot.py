#!/usr/bin/env python3
"""Check real firmware settings migration and language boot in the simulator.

OrbitInk builds English and French into the firmware and reads no interface language from
the SD card (ORBITINK_SD_UI_LANGUAGES = 0, lib/I18n/I18n.h). A language installed by an
earlier firmware (made here with the native installer, which still builds the SD
mechanism) must start in English without erasing the saved choice or the installed copy,
so a rollback finds both again. The picker cases that installed, reapplied or rejected SD
files were removed with that feature; tests/language_cache I18nBuiltinOnlyTest checks
that the picker lists English and French only.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def run(program, installer, output):
    output.mkdir(parents=True, exist_ok=True)
    identities = json.loads((ROOT / "lib/I18n/languages.json").read_text())
    french_index = [item[0] for item in identities].index("FR")
    cases = ["custom", "missing-cache", "numeric", "legacy-binary", "unfinished-save", "corrupt-cache"]
    with tempfile.TemporaryDirectory(prefix="crossink-language-boots-") as temporary:
        for case in cases:
            work = Path(temporary) / case
            state = work / "fs_/.crosspoint"
            state.mkdir(parents=True)
            languages = work / "fs_/.crossink/languages"
            languages.mkdir(parents=True)
            cache = work / "flash.bin"
            env = dict(os.environ, SDL_VIDEODRIVER="dummy", CROSSPOINT_SIM_INPUT_SCRIPT="3000:QUIT",
                       CROSSINK_LANGUAGE_FLASH=str(cache), CROSSINK_TEST_SD=str(work / "fs_"))
            preference = {"language": "ZZ-CUSTOM", "languageCacheGeneration": 1}
            expected_code = "ZZ-CUSTOM"
            if case not in ("missing-cache", "numeric", "legacy-binary", "unfinished-save"):
                source = languages / "custom.yaml"
                source.write_text('_language_code: "ZZ-CUSTOM"\n_language_name: "Community UI"\n'
                                  '_direction: "rtl"\n_keyboard: "HE"\nSTR_SETTINGS_TITLE: "Custom settings"\n')
                prepared = subprocess.run([str(installer), "install", "EN", "0", "/.crossink/languages/custom.yaml"],
                                          env=env, cwd=work, text=True, capture_output=True, check=True)
                assert prepared.stdout.strip() == "ZZ-CUSTOM|1", prepared.stdout
                source.unlink()  # firmware must not require or rediscover the source
            if case == "numeric":
                preference = {"language": french_index}
                expected_code = "FR"
            elif case == "legacy-binary":
                preference = None
                (state / "language.bin").write_bytes(bytes([1, 5]))  # frozen v1 index 5 = PT (Brazil)
                expected_code = "PT"
            elif case == "unfinished-save":
                preference = {"language": "DE"}
                (state / "crossink-settings.json.bak").write_text(json.dumps({"language": "FR"}))
                expected_code = "FR"
            elif case == "corrupt-cache":
                with cache.open("r+b") as stream:
                    stream.seek(0x340000 + 256 + 18)
                    old = stream.read(1)
                    stream.seek(-1, 1)
                    stream.write(bytes([old[0] ^ 1]))
            if preference is not None:
                (state / "crossink-settings.json").write_text(json.dumps(preference))
            process = subprocess.run([str(program)], env=env, cwd=work, text=True, capture_output=True, timeout=25)
            log = process.stdout + process.stderr
            (output / f"{case}.log").write_text(log)
            assert process.returncode == 0, (case, process.returncode, log[-3000:])
            assert "Segmentation fault" not in log and "Assertion failed" not in log, case
            saved = json.loads((state / "crossink-settings.json").read_text())
            assert saved["language"] == expected_code, (case, saved["language"])
            if case in ("custom", "missing-cache", "corrupt-cache"):
                # The saved choice and generation stay for a rollback; the firmware uses English.
                assert "Interface language ZZ-CUSTOM is not built in; using English" in log, log
                assert "Mapped ZZ-CUSTOM" not in log, log
                assert saved.get("languageCacheGeneration") == 1, (case, saved)
            if case in ("custom", "corrupt-cache"):
                assert cache.exists(), case  # the installed copy is not erased
            if case == "unfinished-save":
                assert not (state / "crossink-settings.json.bak").exists()
            print(f"PASS {case}: preferred language {expected_code}", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--program", type=Path, default=ROOT / ".pio/build/eego-a4-simulator/program")
    parser.add_argument("--installer", type=Path, required=True)
    parser.add_argument("--output", type=Path, default=ROOT / ".cache/language-boot-tests")
    args = parser.parse_args()
    run(args.program.resolve(), args.installer.resolve(), args.output.resolve())
