#!/usr/bin/env python3
"""The Metalio E-Ink 4 Plus is usable with its own keys and touch alone (beta.3 n° 39, SIM-P).

The 4 Plus has no Back, Left or Right key: BOOT (Confirm), volume Up/Down, Power and the
Home key under the screen. OrbitInk's 4 Plus simulator keeps the A4 profile, so this smoke
runs it with ORBITINK_SIM_DEVICE_KEYS=metalio-4plus (simulator package patch step 16): the
package's own 4 Plus key rule, every other key ignored from the keyboard and the script.

One run, touch and volume keys only, with the detailed trace on:
- Home -> Library -> a book's detail -> the book, by taps;
- the page turns with a tap and with volume Down;
- Back, Left and Right are refused (nothing traced, the page unchanged);
- a swipe up opens the reader menu, a tap above it closes it (same page);
- a swipe down from the top opens the top drawer, whose Home icon goes Home;
- BookOrbit and Settings tabs, a Settings page opened by a tap and left with its touch
  back arrow (same Settings page as before), then the Home tab;
- the reader saved a position past the start of the book.

Screens are compared on the panel captures (frozen clock, so a repeat is pixel-exact).
A green here is a simulator result, never a device validation.

Usage: python3 scripts/run_touch_only_smoke_test.py [--env metalio-4plus-simulator]
"""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "test/integration/harness"))
from formats import read_progress_bin  # noqa: E402
from PIL import Image  # noqa: E402

# Metalio panel pixels (684x1216 portrait): bottom tabs, first Library tile, reader areas,
# top drawer Home icon, first Settings row and the Settings page back arrow.
HOME_TAB, LIBRARY_TAB, BOOKORBIT_TAB, SETTINGS_TAB = (108, 1166), (264, 1166), (420, 1166), (576, 1166)
FIRST_BOOK = (180, 440)
SHEET_PRIMARY = (342, 485)  # the book detail's primary button (A4 [24,360,504,64], scaled)
PAGE_RIGHT = (600, 600)
ABOVE_MENU = (342, 200)
DRAWER_HOME = (617, 100)
SETTINGS_DISPLAY = (342, 335)  # the Display row (A4 234-306, scaled)
SETTINGS_BACK = (68, 100)
BOOK = "/books/Livre.epub"
READER_STATUS_BAR = 48  # bottom rows of the panel the reader's status bar draws in

# (ms, script item) in order; shots are taken at the listed times.
STEPS = [
    (3000, "TAP:%d,%d" % LIBRARY_TAB),
    (6000, "TAP:%d,%d" % FIRST_BOOK),
    (9000, "TAP:%d,%d" % SHEET_PRIMARY),  # the book detail: its primary button opens the book
    (13000, "TAP:%d,%d" % PAGE_RIGHT),
    (16000, "DOWN"),
    (19000, "BACK"),
    (19500, "LEFT"),
    (20000, "RIGHT"),
    (22000, "SWIPE:0.5,0.8,0.5,0.3,300"),
    (25000, "TAP:%d,%d" % ABOVE_MENU),
    (28000, "SWIPE:0.5,0.01,0.5,0.5,300"),
    (31000, "TAP:%d,%d" % DRAWER_HOME),
    (34000, "TAP:%d,%d" % BOOKORBIT_TAB),
    (37000, "TAP:%d,%d" % SETTINGS_TAB),
    (40000, "TAP:%d,%d" % SETTINGS_DISPLAY),
    (43000, "TAP:%d,%d" % SETTINGS_BACK),
    (46000, "TAP:%d,%d" % HOME_TAB),
    (49000, "QUIT"),
]
SHOTS = {"book": 12000, "tapped": 15000, "volume": 18000, "refused": 21000, "menu_closed": 27000,
         "settings": 39000, "display": 42000, "settings_again": 45000}


def epub_cache_dir(data: Path, sim_path: str) -> Path:
    # Epub::cachePathForFilePath: epub_<FNV-1a 64-bit of the path, decimal>.
    h = 14695981039346656037
    for b in sim_path.encode():
        h = ((h ^ b) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return data / f"epub_{h}"


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--env", default="metalio-4plus-simulator")
    args = parser.parse_args()
    program = ROOT / ".pio/build" / args.env / "program"
    assert program.exists(), f"build the simulator first: pio run -e {args.env}"
    book = sorted((ROOT / "test/epubs").glob("*.epub"))[0]

    with tempfile.TemporaryDirectory(prefix="orbitink-touch-only-") as tmp:
        work = Path(tmp)
        data = work / "fs_" / ".orbitink"
        data.mkdir(parents=True)
        (work / "fs_" / "books").mkdir()
        shutil.copy(book, work / "fs_" / BOOK.lstrip("/"))
        (data / "crossink-settings.json").write_text(
            json.dumps({"diagTrace": 1, "showBootScreen": False, "bookOrbitShortcutIds": 3}))
        env = {k: v for k, v in os.environ.items()
               if not k.startswith(("CROSSPOINT_SIM_", "ORBITINK_SIMULATOR_SMOKE", "ORBITINK_SIM_"))}
        env.update(SDL_VIDEODRIVER="offscreen", CROSSPOINT_SIM_SD=str(work / "fs_"),
                   ORBITINK_SIM_FROZEN_UTC="1765870000", ORBITINK_SIM_DEVICE_KEYS="metalio-4plus",
                   CROSSPOINT_SIM_INPUT_SCRIPT=";".join(f"{ms}:{item}" for ms, item in STEPS),
                   CROSSPOINT_SIM_SCREENSHOTS=";".join(f"{ms}:{work}/{name}.bmp" for name, ms in SHOTS.items()))
        result = subprocess.run([str(program)], cwd=work, env=env, text=True, capture_output=True, timeout=300)
        out = result.stdout + result.stderr
        assert result.returncode == 0, (result.returncode, out[-3000:])
        assert "[SIMINPUT] FAIL" not in out, out[-3000:]
        trace = [line.split("[TRC] ", 1)[1] for line in out.splitlines() if "[TRC] " in line]

        def shot(name, page_only=False):
            path = work / f"{name}.bmp"
            assert path.is_file(), f"no capture {name}"
            image = Image.open(path).convert("L")
            if page_only:
                # The reader's page, without its bottom status bar: the page count there
                # turns exact (~1/1 -> 1/1) once the book is indexed, whatever the input.
                image = image.crop((0, 0, image.width, image.height - READER_STATUS_BAR))
            return image.tobytes()

        opened = [line[len("screen open "):] for line in trace if line.startswith("screen open ")]
        expected = ["Library", "BookSheet", "EpubReader", "EpubReaderDrawer", "EpubReader", "FrontlightPanel",
                    "Home", "BookOrbitHub", "Settings", "Home"]
        it = iter(opened)
        missing = [name for name in expected if name not in it]
        assert not missing, f"screens not reached in order: {missing}; opened {opened}"
        print("PASS screens opened by touch:", " -> ".join(expected), flush=True)

        assert shot("tapped") != shot("book"), "a tap on the page did not turn it"
        assert shot("volume") != shot("tapped"), "volume Down did not turn the page"
        assert any(line == "input down press" for line in trace), "volume Down not traced"
        print("PASS page turned by a tap and by volume Down", flush=True)

        refused = [line for line in trace if re.match(r"input (back|left|right) ", line)]
        assert not refused, f"keys the 4 Plus lacks reached the firmware: {refused}"
        assert shot("refused", True) == shot("volume", True), "a refused key changed the page"
        print("PASS Back, Left and Right refused (4 Plus keys)", flush=True)

        assert shot("menu_closed", True) == shot("volume", True), "closing the reader menu by touch lost the page"
        print("PASS reader menu opened by a swipe up and closed by a tap", flush=True)

        assert shot("display") != shot("settings"), "the Settings row tap opened nothing"
        assert shot("settings_again") == shot("settings"), "the touch back arrow did not return to Settings"
        print("PASS Settings page opened by a tap and left with its touch back arrow", flush=True)

        saved = read_progress_bin(epub_cache_dir(data, BOOK) / "progress.bin")
        assert saved is not None, "the reader saved no position"
        position = (saved.get("spine", 0), saved.get("page", 0))
        assert position > (0, 0), f"saved position {saved} is still the start of the book"
        print(f"PASS reader left by touch with its position saved ({position})", flush=True)
    print("Touch-only smoke passed (Metalio 4 Plus keys)", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
