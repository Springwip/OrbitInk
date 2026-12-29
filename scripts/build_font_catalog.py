#!/usr/bin/env python3
"""Build the font catalog that Manage Fonts downloads from the OrbitInk-Assets repository.

Usage:
  scripts/build_font_catalog.py <OrbitInk-Assets checkout> [--cache <folder>]

Writes fonts/: fonts.json, four outline files per family of
lib/EpdFont/scripts/sd-fonts.yaml, and each licence in licenses/. Requires fonttools and pyyaml.
Put the folder online before the firmware that reads it.

- Families whose licence reserves their name are published exactly as their authors made them.
- The others are cut to the scripts the catalog names; variable fonts are first set to one weight.
- Bitter and Lexend Deca are the faces of the firmware itself (lib/EpdFont/scalableFonts).
"""
import argparse
import hashlib
import json
import re
import sys
import urllib.request
import zlib
from pathlib import Path

import yaml
from fontTools import subset
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer

ROOT = Path(__file__).resolve().parents[1]
EPD_FONT = ROOT / "lib/EpdFont"
sys.path.insert(0, str(EPD_FONT / "scripts"))
from cpfont_version import FONTS_MANIFEST_VERSION  # noqa: E402

# Regular comes last: the reader offers Lexend Deca as soon as that file is on the card, so an
# interrupted download never shows an incomplete font.
STYLES = {"bold": "Bold", "italic": "Italic", "bolditalic": "BoldItalic", "regular": "Regular"}
FIRMWARE_FACES = {"Bitter": "bitter", "Lexend Deca": "lexenddeca"}
MAX_FILE = 2 * 1024 * 1024  # HalScalableFont::MaxFileBytes
MAX_FAMILY = 6 * 1024 * 1024  # HalScalableFont::MaxFamilyBytes


def interval_presets() -> dict:
    source = (EPD_FONT / "scripts/fontconvert_sdcard.py").read_text()
    table = re.search(r"^INTERVAL_PRESETS = (\{.*?^\})", source, re.M | re.S).group(1)
    return eval(table, {"__builtins__": {}})  # our own source: a literal table of numbers


def fetch(source: str, cache: Path) -> Path:
    if not source.startswith("https://"):
        return EPD_FONT / source
    cache.mkdir(parents=True, exist_ok=True)
    path = cache / (hashlib.sha256(source.encode()).hexdigest()[:16] + Path(source).suffix)
    if not path.exists():
        with urllib.request.urlopen(source, timeout=60) as response:
            path.write_bytes(response.read())
    return path


def draw_missing_box(font: TTFont) -> None:
    """Gives a box to a font whose sign for a missing letter is empty."""
    if "glyf" not in font or font["glyf"][".notdef"].numberOfContours:
        return
    width, height = font["hmtx"][".notdef"][0] or font["head"].unitsPerEm // 2, font["OS/2"].sCapHeight
    side, stroke = width // 10, font["head"].unitsPerEm // 25
    pen = TTGlyphPen(None)
    for inset, step in ((0, 1), (stroke, -1)):
        left, right, bottom, top = side + inset, width - side - inset, inset, height - inset
        corners = [(left, bottom), (left, top), (right, top), (right, bottom)][::step]
        pen.moveTo(corners[0])
        for corner in corners[1:]:
            pen.lineTo(corner)
        pen.closePath()
    font["glyf"][".notdef"] = pen.glyph()
    font["hmtx"][".notdef"] = (width, side)


def cut(source: Path, target: Path, family: str, style: str, spec: dict, points: set) -> None:
    font = TTFont(source, recalcTimestamp=False)
    if "variable" in spec:
        axes = {axis.axisTag: axis.defaultValue for axis in font["fvar"].axes} | spec["variable"]
        font = instancer.instantiateVariableFont(font, axes)
    for name_id, value in ((1, family), (2, style), (4, f"{family} {style}"), (16, family), (17, style)):
        font["name"].setName(value, name_id, 3, 1, 0x409)
    bold, italic = "Bold" in style, "Italic" in style
    font["OS/2"].usWeightClass = 700 if bold else 400
    font["OS/2"].fsSelection = (32 if bold else 0) | (1 if italic else 0) | (0 if bold or italic else 64)
    font["head"].macStyle = (1 if bold else 0) | (2 if italic else 0)
    draw_missing_box(font)
    options = subset.Options()
    options.name_IDs = ["*"]
    options.layout_features = ["*"]
    options.hinting = False
    # A letter the font lacks shows as its box, not as a silent gap.
    options.notdef_outline = True
    options.recalc_timestamp = False
    subsetter = subset.Subsetter(options=options)
    subsetter.populate(unicodes=points)
    subsetter.subset(font)
    font.save(target)


def check_face(path: Path, style: str) -> None:
    """The reader finds a face's style from its weight, its italic flag or its file name."""
    font = TTFont(path, lazy=True)
    if "fvar" in font:
        sys.exit(f"{path.name}: variable font")
    if (font["OS/2"].usWeightClass >= 600) != ("Bold" in style):
        sys.exit(f"{path.name}: weight {font['OS/2'].usWeightClass} does not say {style}")
    if font["OS/2"].fsSelection & 1 and "Italic" not in style:
        sys.exit(f"{path.name}: marked italic")
    if path.stat().st_size > MAX_FILE:
        sys.exit(f"{path.name}: larger than the reader accepts")


def build_family(family: dict, output: Path, cache: Path, presets: dict) -> dict:
    name = family["name"]
    stem = name.replace(" ", "")
    # Phonetic letters, for the pronunciations in dictionaries.
    points = {0xFFFD, *range(0x0250, 0x02B0), *range(0x1D00, 0x1DC0)}
    for preset in family["intervals"].split(",") + ["builtin", "reading"]:
        for start, end in presets[preset]:
            points.update(range(start, end + 1))
    files = []
    for key, style in STYLES.items():
        spec = family["styles"][key]
        if name in FIRMWARE_FACES:
            source = EPD_FONT / f"scalableFonts/{FIRMWARE_FACES[name]}_{key}.ttf"
        else:
            source = fetch(spec["url"], cache)
        extension = ".otf" if TTFont(source, lazy=True).sfntVersion == "OTTO" else ".ttf"
        target = output / f"{stem}-{style}{extension}"
        if name in FIRMWARE_FACES or family.get("reserved_name"):
            target.write_bytes(source.read_bytes())
        else:
            cut(source, target, name, style, spec, points)
        check_face(target, style)
        data = target.read_bytes()
        files.append({"name": target.name, "size": len(data), "crc32": zlib.crc32(data)})
    total = sum(file["size"] for file in files)
    if total > MAX_FAMILY:
        sys.exit(f"{name}: {total} bytes, larger than the reader accepts")
    (output / "licenses" / f"{stem}.txt").write_bytes(fetch(family["license"], cache).read_bytes())
    print(f"{name}: {total / 1024:.0f} KB{' (unmodified)' if family.get('reserved_name') else ''}")
    return {"name": name, "description": family["description"], "languages": family.get("languages", ""), "files": files}


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("output", type=Path)
    parser.add_argument("--cache", type=Path, default=ROOT / ".pio/font-sources", help="downloaded source fonts")
    args = parser.parse_args()
    output = args.output / "fonts"
    (output / "licenses").mkdir(parents=True, exist_ok=True)
    families = yaml.safe_load((EPD_FONT / "scripts/sd-fonts.yaml").read_text())["families"]
    presets = interval_presets()
    entries = [build_family(family, output, args.cache, presets) for family in sorted(families, key=lambda f: f["name"])]
    manifest = {"version": FONTS_MANIFEST_VERSION, "families": entries}
    (output / "fonts.json").write_text(json.dumps(manifest, indent=1, ensure_ascii=False) + "\n")
    print(f"{len(entries)} families, {sum(f['size'] for e in entries for f in e['files']) / 1e6:.1f} MB in {output}")


if __name__ == "__main__":
    main()
