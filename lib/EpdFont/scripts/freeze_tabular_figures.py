#!python3
"""Writes a copy of a font whose digits, comma, period and colon are its tabular forms.

Inter's default digits are proportional; its `tnum` OpenType feature swaps in
equal-width forms (zero.tf ...). fontconvert.py renders glyphs by character, without
OpenType features, so the swap is made in the character map instead: the tabular
glyphs become the glyphs of those characters. Big numbers then keep their width as
they change ("11" is as wide as "88"), at no cost in the firmware.

Usage: freeze_tabular_figures.py <in.ttf> <out.ttf>
"""
import sys

from fontTools.ttLib import TTFont


def tabular_mapping(font):
    mapping = {}
    gsub = font["GSUB"].table
    for record in gsub.FeatureList.FeatureRecord:
        if record.FeatureTag != "tnum":
            continue
        for index in record.Feature.LookupListIndex:
            for subtable in gsub.LookupList.Lookup[index].SubTable:
                mapping.update(getattr(subtable, "mapping", {}) or {})
    return mapping


def main(source, target):
    font = TTFont(source)
    mapping = tabular_mapping(font)
    if not mapping:
        sys.exit(f"{source}: no tnum feature")
    swapped = 0
    for table in font["cmap"].tables:
        if not table.isUnicode():
            continue
        for code in [ord(c) for c in "0123456789,.:"]:
            glyph = table.cmap.get(code)
            if glyph in mapping:
                table.cmap[code] = mapping[glyph]
                swapped += 1
    if not swapped:
        sys.exit(f"{source}: nothing to swap")
    font.save(target)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
