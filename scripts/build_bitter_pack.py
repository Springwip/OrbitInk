#!/usr/bin/env python3
"""Build the Bitter SD resource pack (fonts/Bitter/) used by EEGO A4 and Metalio builds.

Bitter is no longer embedded in the firmware: the reader loads these four faces
from /fonts/Bitter/ (or /.fonts/Bitter/) on the SD card and falls back to
Lexend Deca when they are missing or damaged. The faces are the same prepared
outlines the firmware used to embed, so rendering is unchanged.

Usage:
  scripts/build_bitter_pack.py <output-dir> [--zip <archive.zip>]
The output directory receives fonts/Bitter/...; copy its "fonts" folder to the
root of the SD card.
"""
import argparse
import shutil
import struct
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "lib/EpdFont/scalableFonts"
FACES = {
    "bitter_regular.ttf": "Bitter-Regular.ttf",
    "bitter_bold.ttf": "Bitter-Bold.ttf",
    "bitter_italic.ttf": "Bitter-Italic.ttf",
    "bitter_bolditalic.ttf": "Bitter-BoldItalic.ttf",
}
README = """Bitter for OrbitInk
===================

Copy this "Bitter" folder into /fonts/ on the SD card (the result is
/fonts/Bitter/Bitter-Regular.ttf and the three other styles), then choose
Bitter under Reader > Font. Keep all four files: when one is missing or
damaged, the reader uses Lexend Deca instead and keeps your Bitter choice.

Bitter is licensed under the SIL Open Font License 1.1 (see OFL.txt).
"""


def sfnt_checksum_ok(data: bytes) -> bool:
    padded = data + b"\0" * (-len(data) % 4)
    total = sum(struct.unpack(f">{len(padded) // 4}I", padded)) & 0xFFFFFFFF
    return total == 0xB1B0AFBA


def build(output: Path) -> Path:
    family = output / "fonts" / "Bitter"
    family.mkdir(parents=True, exist_ok=True)
    for source, target in FACES.items():
        data = (SOURCE / source).read_bytes()
        if not sfnt_checksum_ok(data):
            sys.exit(f"{source}: sfnt checksum mismatch; the firmware would reject this face")
        (family / target).write_bytes(data)
    shutil.copyfile(SOURCE / "licenses" / "Bitter-OFL.txt", family / "OFL.txt")
    (family / "README.txt").write_text(README)
    return family


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("output", type=Path)
    parser.add_argument("--zip", type=Path, help="also write a zip whose root holds the fonts/ folder")
    args = parser.parse_args()
    family = build(args.output)
    if args.zip:
        with zipfile.ZipFile(args.zip, "w", zipfile.ZIP_DEFLATED) as archive:
            for path in sorted(family.iterdir()):
                archive.write(path, f"fonts/Bitter/{path.name}")
    print(family)


if __name__ == "__main__":
    main()
