# Drop-cap fixture font

`NotoSans-subset-no-H.ttf` is Noto Sans Regular
(`lib/EpdFont/builtinFonts/source/NotoSans/NotoSans-Regular.ttf`, SIL Open Font License 1.1,
see `OFL.txt` beside it) reduced with fontTools to the letters of the French sentence used by
`scripts/run_drop_cap_subset_font_test.py`, without `H` and with an empty `.notdef`, as
Calibre subsets publisher fonts. It reproduces the 0.1.0-beta.3 A4 report D2 (a drop cap
scaled from a missing `H`).

Regenerate:

```python
from fontTools import subset
from fontTools.ttLib import TTFont
text = ("’aime le jeudi soir. Une phrase assez longue pour remplir le paragraphe à côté de la "
        "lettrine, qui continue encore. C’est un moment agréable, une parenthèse dans la semaine.J")
options = subset.Options(); options.name_IDs = ["*"]; options.notdef_outline = False
font = TTFont("lib/EpdFont/builtinFonts/source/NotoSans/NotoSans-Regular.ttf")
subsetter = subset.Subsetter(options); subsetter.populate(text=text); subsetter.subset(font)
font.save("test/fixtures/drop-cap/NotoSans-subset-no-H.ttf")
```
