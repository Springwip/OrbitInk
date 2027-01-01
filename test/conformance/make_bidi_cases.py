#!/usr/bin/env python3
"""Writes cases/bidi.txt: lines mixing Hebrew, Arabic, Latin, digits and signs, and their display order.

The order is computed here by GNU FriBidi (an implementation of Unicode UAX#9), never by OrbitInk.
Arabic letters are limited to those that do not join their left neighbour: the order is what is
tested, MiniBidiArabicTest covers the joining.

    apt install libfribidi0 && python3 make_bidi_cases.py

Columns: kind (T = one text, W = order of the words), paragraph direction, text, expected.
"""
from ctypes import CDLL, byref, c_byte, c_int, c_uint32
from pathlib import Path
import random

fribidi = CDLL("libfribidi.so.0")
PAR = {0: 0x110, 1: 0x111}  # FRIBIDI_PAR_LTR, FRIBIDI_PAR_RTL
for name in ("fribidi_get_par_embedding_levels_ex", "fribidi_reorder_line"):
    getattr(fribidi, name).restype = c_byte

ALPHABETS = ["abCdef", "אבגדמת", "123097", "  \u00a0 ", "()[]«»", ".,:-!?", "$%+/€#\u2030\u2212", "ادروذز", "١٢٣٤٥٦",
             "\"'…–’“*"]


def resolve(text, rtl):
    """Returns the displayed text and, for each displayed character, its place in the source."""
    n = len(text)
    source = (c_uint32 * n)(*map(ord, text))
    types, brackets, levels = (c_uint32 * n)(), (c_uint32 * n)(), (c_byte * n)()
    direction = c_uint32(PAR[rtl])
    fribidi.fribidi_get_bidi_types(source, n, types)
    fribidi.fribidi_get_bracket_types(source, n, types, brackets)
    assert fribidi.fribidi_get_par_embedding_levels_ex(types, brackets, n, byref(direction), levels)
    places = (c_int * n)(*range(n))
    fribidi.fribidi_shape_mirroring(levels, n, source)
    assert fribidi.fribidi_reorder_line(0x2, types, n, 0, direction, levels, source, places)
    return "".join(map(chr, source)), list(places)


def word_order(words, rtl):
    """Order of the words on the line, or None when one word is displayed in two pieces."""
    owner = [i for i, word in enumerate(words) for _ in range(len(word) + 1)][:-1]
    text = " ".join(words)
    order = []
    for place in resolve(text, rtl)[1]:
        if text[place] == " " or (order and order[-1] == owner[place]):
            continue
        if owner[place] in order:
            return None
        order.append(owner[place])
    return order


def main():
    rng = random.Random(20270101)
    lines = []
    written = ["אמר (שלום) לכולם.", "הוא אמר “שלום” והלך", "מחיר: 25 € (כולל)", "(abc) אבג [12]", "١٢ ٣٤", "12 34", "50% - 60%",
               "دار ١٢٣ (abc)", "a (ב) c", "אבג ... ", "C++ ו-C#", "[(א) b]"]
    for text in written:
        for rtl in (0, 1):
            lines.append(("T", rtl, text, resolve(text, rtl)[0]))
    while len(lines) < 1200:
        text = "".join(rng.choice(rng.choice(ALPHABETS)) if rng.random() < .3 else
                       "".join(rng.choices(rng.choice(ALPHABETS), k=rng.randint(1, 4))) for _ in range(rng.randint(2, 7)))
        rtl = len(lines) % 2
        lines.append(("T", rtl, text, resolve(text, rtl)[0]))
    while len(lines) < 2000:
        words = ["".join(rng.choices(rng.choice([a for a in ALPHABETS if " " not in a]), k=rng.randint(1, 4)))
                 for _ in range(rng.randint(2, 7))]
        rtl = len(lines) % 2
        order = word_order(words, rtl)
        if order is not None:
            lines.append(("W", rtl, " ".join(words), " ".join(map(str, order))))
    out = Path(__file__).with_name("cases") / "bidi.txt"
    out.write_text("".join("\t".join(map(str, line)) + "\n" for line in lines), encoding="utf-8")


if __name__ == "__main__":
    main()
