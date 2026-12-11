#!/usr/bin/env python3
"""Capture the beta README's gallery from the Metalio E-Ink 4 Plus simulator.

This runs scripts/readme_gallery.py, the EEGO A4 gallery, on the
metalio-4plus-simulator build (684x1216 in portrait, 297 ppi layout), so every
image is what the beta firmware itself drew against a throwaway BookOrbit
server. Only the taps that land on a different spot of the larger screen
differ. The web portal is the same on both devices and is not captured here.

Usage:
  python3 scripts/metalio_readme_gallery.py                  # into docs/images/metalio-4plus
  python3 scripts/metalio_readme_gallery.py --reuse-card --only reader
  python3 scripts/metalio_readme_gallery.py --down

Needs what readme_gallery.py needs, with
`pio run -e metalio-4plus-simulator` (after
test/integration/ci/patch_simulator_package.py metalio-4plus-simulator).
"""

from __future__ import annotations

import os
import sys
from dataclasses import replace
from pathlib import Path

os.environ["CROSSINK_SIM_ENV"] = "metalio-4plus-simulator"
sys.path.insert(0, str(Path(__file__).resolve().parent))

import readme_gallery as gallery  # noqa: E402

gallery.WORK = gallery.ROOT / ".pio" / "readme-gallery-metalio"
gallery.OUT = gallery.ROOT / "docs" / "images" / "metalio-4plus"

# Taps placed on the 4 Plus layout, in its portrait coordinates.
TAPS = {
    # The menu's BookOrbit tile, top right.
    "catalog": [*gallery.MENU, "5000:TAP:551,172"],
    # Hold "gallery" on the chapter's second paragraph.
    "dictionary": ["9000:TAP:160,384,1500"],
}

_a4_shots = gallery.shots


def metalio_shots() -> list[gallery.Shot]:
    return [replace(shot, script=TAPS.get(shot.name, shot.script)) for shot in _a4_shots()]


gallery.shots = metalio_shots

if __name__ == "__main__":
    args = sys.argv[1:]
    # The portal is device-independent: keep it out unless asked for.
    if "--only" not in args and "--down" not in args:
        for shot in metalio_shots():
            args += ["--only", shot.name]
    sys.argv = [sys.argv[0], "--out", str(gallery.OUT), *args]
    raise SystemExit(gallery.main())
