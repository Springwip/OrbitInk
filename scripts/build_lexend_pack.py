#!/usr/bin/env python3
"""Build the Lexend Deca SD resource pack (fonts/Lexend Deca/) used by EEGO A4 and Metalio builds.

The firmware embeds Bitter alone: the reader loads these four faces
from /fonts/Lexend Deca/ (or /.fonts/Lexend Deca/) on the SD card and falls back to
Bitter when they are missing or damaged. The faces are the same prepared
outlines the firmware used to embed, so rendering is unchanged.

Usage:
  scripts/build_lexend_pack.py <output-dir> [--zip <archive.zip>]
The output directory receives fonts/Lexend Deca/...; copy its "fonts" folder to the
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
    "lexenddeca_regular.ttf": "LexendDeca-Regular.ttf",
    "lexenddeca_bold.ttf": "LexendDeca-Bold.ttf",
    "lexenddeca_italic.ttf": "LexendDeca-Italic.ttf",
    "lexenddeca_bolditalic.ttf": "LexendDeca-BoldItalic.ttf",
}
README = """Lexend Deca for OrbitInk
========================

Copy this "Lexend Deca" folder into /fonts/ on the SD card (the result is
/fonts/Lexend Deca/LexendDeca-Regular.ttf and the three other styles), then choose
Lexend Deca under Reader > Font. Keep all four files: when one is missing or
damaged, the reader uses Bitter instead and keeps your Lexend Deca choice.

Lexend Deca is licensed under the SIL Open Font License 1.1 (see OFL.txt).
"""


def sfnt_checksum_ok(data: bytes) -> bool:
    padded = data + b"\0" * (-len(data) % 4)
    total = sum(struct.unpack(f">{len(padded) // 4}I", padded)) & 0xFFFFFFFF
    return total == 0xB1B0AFBA


def build(output: Path) -> Path:
    family = output / "fonts" / "Lexend Deca"
    family.mkdir(parents=True, exist_ok=True)
    for source, target in FACES.items():
        data = (SOURCE / source).read_bytes()
        if not sfnt_checksum_ok(data):
            sys.exit(f"{source}: sfnt checksum mismatch; the firmware would reject this face")
        (family / target).write_bytes(data)
    shutil.copyfile(SOURCE / "licenses" / "LexendDeca-OFL.txt", family / "OFL.txt")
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
                archive.write(path, f"fonts/Lexend Deca/{path.name}")
    print(family)


if __name__ == "__main__":
    main()
