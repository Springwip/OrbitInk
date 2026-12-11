#!/usr/bin/env python3
"""Capture a gallery of firmware screens from the simulator's real renderer.

Each shot starts the simulator on a fresh SD folder, plays an input script and
saves the panel at a given time. Nothing here is a mock-up: every PNG is what
the firmware drew. Used for the Metalio E-Ink 4 Plus (1216x684) beta, where no
device is available yet, and for side-by-side checks with other profiles.

Usage:
  python3 scripts/simulator_gallery.py --env metalio-4plus-simulator --out .pio/gallery
  python3 scripts/simulator_gallery.py --env metalio-4plus-simulator --only home_bookorbit

Build the env first (pio run -e <env>). On Linux without a display the script
wraps the simulator in xvfb-run.
"""

from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FIXTURES = ROOT / "test" / "epubs"

# Values of CrossPointSettings enums the shots set (see src/CrossPointSettings.h).
UI_THEME_LYRA = 1
UI_THEME_BOOKORBIT = 8
BOOKORBIT_SHORTCUT_IDS = 3

BOOKS = [
    "test_kerning_ligature.epub",
    "test_mixed_images.epub",
    "test_jpeg_images.epub",
    "test_force_paragraph_indents.epub",
    "test_block_font_sizes.epub",
]
OPEN_BOOK = "/books/test_kerning_ligature.epub"


@dataclass
class Shot:
    name: str
    title: str
    settings: dict = field(default_factory=dict)
    state: dict | None = None
    script: str = ""
    at_ms: int = 6000


def shots() -> list[Shot]:
    reading = {"openEpubPath": OPEN_BOOK, "lastSleepFromReader": True, "showBootScreen": False}
    return [
        Shot("home_lyra", "Home (Lyra theme), no book open", {"uiTheme": UI_THEME_LYRA}),
        Shot("home_lyra_book", "Home (Lyra theme), book open", {"uiTheme": UI_THEME_LYRA},
             {"openEpubPath": OPEN_BOOK}),
        Shot("home_bookorbit", "BookOrbit Home, no server", {"uiTheme": UI_THEME_BOOKORBIT},
             {"openEpubPath": OPEN_BOOK}),
        Shot("reader_page", "Reader, first page", {"uiTheme": UI_THEME_BOOKORBIT}, reading, at_ms=9000),
        Shot("browse_files", "Browse Files", {"uiTheme": UI_THEME_LYRA}, None, "7000:CONFIRM", at_ms=9000),
        Shot("library", "Library", {"uiTheme": UI_THEME_LYRA}, None, "7000:DOWN;8000:CONFIRM", at_ms=10500),
        Shot("file_transfer", "File Transfer menu", {"uiTheme": UI_THEME_LYRA}, None,
             "7000:DOWN;7600:DOWN;8400:CONFIRM", at_ms=10500),
        Shot("settings", "Settings, Display tab", {"uiTheme": UI_THEME_LYRA}, None,
             "7000:DOWN;7600:DOWN;8200:DOWN;9000:CONFIRM", at_ms=11000),
        Shot("reader_page_next", "Reader, after a page turn", {"uiTheme": UI_THEME_BOOKORBIT}, reading,
             "8000:DOWN", at_ms=11000),
    ]


def prepare_sd(sd: Path, shot: Shot) -> None:
    crosspoint = sd / ".crosspoint"
    crosspoint.mkdir(parents=True)
    books = sd / "books"
    books.mkdir()
    for name in BOOKS:
        source = FIXTURES / name
        if source.is_file():
            shutil.copy(source, books / name)
    settings = {"bookOrbitShortcutIds": BOOKORBIT_SHORTCUT_IDS, **shot.settings}
    (crosspoint / "crossink-settings.json").write_text(json.dumps(settings))
    if shot.state is not None:
        (crosspoint / "state.json").write_text(json.dumps(shot.state))


def to_png(bmp: Path, png: Path) -> None:
    try:
        from PIL import Image
    except ImportError:  # keep the BMP rather than fail the whole gallery
        shutil.move(bmp, png.with_suffix(".bmp"))
        return
    Image.open(bmp).convert("L").save(png, optimize=True)
    bmp.unlink()


def run_shot(program: Path, shot: Shot, out: Path, timeout_s: int) -> bool:
    with tempfile.TemporaryDirectory() as tmp:
        sd = Path(tmp) / "fs_"
        prepare_sd(sd, shot)
        bmp = Path(tmp) / f"{shot.name}.bmp"
        quit_at = shot.at_ms + 1500
        env = {
            **os.environ,
            "CROSSPOINT_SIM_SD": str(sd),
            "CROSSPOINT_SIM_SCREENSHOTS": f"{shot.at_ms}:{bmp}",
            "CROSSPOINT_SIM_INPUT_SCRIPT": ";".join(filter(None, [shot.script, f"{quit_at}:QUIT"])),
        }
        command = [str(program)]
        if sys.platform.startswith("linux") and not os.environ.get("DISPLAY") and shutil.which("xvfb-run"):
            command = ["xvfb-run", "-a", "-s", "-screen 0 2000x2000x24", *command]
        result = subprocess.run(command, cwd=tmp, env=env, capture_output=True, timeout=timeout_s)
        if not bmp.is_file():
            sys.stderr.write(f"[{shot.name}] no screenshot (exit {result.returncode})\n")
            sys.stderr.write(result.stdout.decode(errors="replace")[-2000:])
            return False
        to_png(bmp, out / f"{shot.name}.png")
        return True


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--env", default="metalio-4plus-simulator")
    parser.add_argument("--out", type=Path, default=ROOT / ".pio" / "gallery")
    parser.add_argument("--only", action="append", default=[])
    parser.add_argument("--timeout", type=int, default=90)
    args = parser.parse_args()

    program = ROOT / ".pio" / "build" / args.env / "program"
    if not program.is_file():
        sys.exit(f"{program} missing: run `pio run -e {args.env}` first")
    args.out.mkdir(parents=True, exist_ok=True)

    selected = [s for s in shots() if not args.only or s.name in args.only]
    index = []
    failed = 0
    for shot in selected:
        ok = run_shot(program, shot, args.out, args.timeout)
        failed += not ok
        index.append({"name": shot.name, "title": shot.title, "file": f"{shot.name}.png", "ok": ok})
        print(f"{'ok ' if ok else 'FAIL'} {shot.name}")
    (args.out / "index.json").write_text(json.dumps({"env": args.env, "shots": index}, indent=2))
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
