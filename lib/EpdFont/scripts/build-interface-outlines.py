#!python3
"""Builds the outlines of the Metalio E-Ink 4 Plus interface (lib/EpdFont/scalableFonts/interface/).

That interface is drawn from outlines at run time, in exact pixels, with 16-level contours
(src/UiFonts.cpp). Newsreader comes in its two optical sizes, titles (30, weight axis kept) and
text (14, weight 455); Instrument Sans keeps its weight axis. Its tabular figures and
percent sign, which the firmware cannot reach through OpenType features, are also mapped at
U+E030-E03A. Inter supplies
the characters neither has (Cyrillic and some signs), as in the other interface faces, with the
Hebrew letters of IBM Plex Sans Hebrew.

Usage: build-interface-outlines.py (needs fontTools)
"""
from pathlib import Path

from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.ttLib.scaleUpem import scale_upem
from fontTools.varLib import instancer

FONTS = Path(__file__).resolve().parents[1]
SOURCE = FONTS / "builtinFonts/source"
OUTPUT = FONTS / "scalableFonts/interface"
TABULAR_BASE = 0xE030

# The characters of the interface faces: fontconvert.py's default ranges, without control codes.
RANGES = [
    (0x20, 0x7E), (0xA0, 0x24F), (0x300, 0x36F), (0x400, 0x4FF), (0x1EA0, 0x1EF9), (0x2000, 0x206F),
    (0x2070, 0x209F), (0x20A0, 0x20CF), (0x2190, 0x21FF), (0x2200, 0x22FF),
]  # fmt: skip
# Newsreader sets Latin titles and texts; what falls outside comes from Inter.
SERIF_RANGES = [(0x20, 0x7E), (0xA0, 0x17F), (0x218, 0x21B), (0x300, 0x30C), (0x2010, 0x203A), (0x20AC, 0x20AC)]
SERIF = {code for first, last in SERIF_RANGES for code in range(first, last + 1)}
HEBREW = range(0x5D0, 0x5EB)
LATIN = set(range(0x20, 0x7F)) | set(range(0xA0, 0x180))
WANTED = {code for first, last in RANGES for code in range(first, last + 1)}


def cut(font, codes, features):
    options = subset.Options()
    options.layout_features = features
    options.hinting = False
    options.desubroutinize = True
    options.name_IDs = [1, 2]
    cutter = subset.Subsetter(options)
    cutter.populate(unicodes=codes)
    cutter.subset(font)
    return font


def map_tabular_figures(font):
    order = set(font.getGlyphOrder())
    for table in font["cmap"].tables:
        if table.isUnicode():
            for digit in range(10):
                glyph = f"{table.cmap[0x30 + digit]}.tf"
                assert glyph in order, glyph
                table.cmap[TABULAR_BASE + digit] = glyph
            percent = f"{table.cmap[0x25]}.tf"
            if percent in order:
                table.cmap[TABULAR_BASE + 10] = percent
            else:  # Inter has none, and a private character of its own there
                table.cmap.pop(TABULAR_BASE + 10, None)


def add_hebrew(font, filename):
    """Copies the Hebrew letters into an Inter face, so that one backup file per weight holds everything."""
    source = TTFont(SOURCE / "IBMPlexSansHebrew" / filename)
    scale_upem(source, font["head"].unitsPerEm)
    letters = source.getBestCmap()
    for code in HEBREW:
        name = letters[code]
        assert name not in font["glyf"].glyphs and not source["glyf"][name].isComposite(), name
        glyph = source["glyf"][name]
        glyph.removeHinting()
        font["glyf"][name] = glyph
        font["hmtx"][name] = source["hmtx"][name]
        for table in font["cmap"].tables:
            if table.isUnicode():
                table.cmap[code] = name


def main():
    OUTPUT.mkdir(parents=True, exist_ok=True)
    newsreader = SOURCE / "Newsreader/Newsreader-Variable.ttf"
    title = instancer.instantiateVariableFont(TTFont(newsreader), {"opsz": 30, "wght": (400, 660, 800)})
    text = instancer.instantiateVariableFont(TTFont(newsreader), {"opsz": 14, "wght": 455})
    sans = instancer.instantiateVariableFont(TTFont(SOURCE / "InstrumentSans/InstrumentSans-Variable.ttf"), {"wdth": 100})
    map_tabular_figures(sans)
    inter_bold = TTFont(SOURCE / "Inter/Inter-Bold.ttf")
    map_tabular_figures(inter_bold)
    figures = {TABULAR_BASE + digit for digit in range(11)}
    covered = set(sans.getBestCmap()) & set(title.getBestCmap()) & SERIF
    for name, font, codes in (
        ("newsreader_title", title, SERIF),
        ("newsreader_text", text, SERIF),
        ("instrument", sans, WANTED | figures),
        ("inter_regular", TTFont(SOURCE / "Inter/Inter-Regular.ttf"), WANTED - covered),
        ("inter_bold", inter_bold, WANTED - covered | LATIN | figures),
    ):
        features = [] if name.startswith("inter") else ["kern", "liga"]
        cut(font, codes, features)
        if name.startswith("inter"):
            add_hebrew(font, f"IBMPlexSansHebrew-{name.removeprefix('inter_').title()}.ttf")
        font.save(OUTPUT / f"{name}.ttf")
        print(name, (OUTPUT / f"{name}.ttf").stat().st_size)


if __name__ == "__main__":
    main()
