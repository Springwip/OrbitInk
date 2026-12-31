# UI font and icon rendering (1-bit)

Status: implemented for 2.1.0-beta.4, checked in the simulator (EEGO A4 and Metalio E-Ink 4
Plus, French and English). Not yet validated on a device.

The interface draws its text and icons in black and white (1 bit per pixel). This page
explains how the built-in UI fonts and the icons are rasterised, and how to regenerate them.
The Metalio adds grey edges to its text and icons (see below).
The reading fonts (2-bit, anti-aliased) and the reading engine are not concerned.

## Fonts

Inter 4.001 ships without TrueType hinting instructions. Rasterised as it was, its stems fell
on fractional pixels, and the converter then counted any pixel at least 2/15 covered (about
12 %) as ink. The result was 2-3 px stems and about 40 % more ink than the design, with
uneven weight from one letter to the next.

Every UI face is now converted with:

- FreeType's auto-hinter in light mode (`--force-autohint --light-hinting`): stems, the
  x-height and the baseline snap to the pixel grid vertically; horizontal shapes and the
  designed advances are kept, so letter spacing does not drift;
- a 40 % coverage cutoff (`--mono-threshold 6`).

The sizes are the design's own, in pixels: 17, 21 and 25 px for Inter, 29 and 40 px for the
ChareInk7 titles, tightened by 0.5 and 0.7 px (`--tracking`). `fontconvert.py` takes a size in
points, which may be a fraction (17 px is 8.16 pt), and the renderer keeps the fractions of a
pixel between letters (`EpdFontData::exactSteps`), so a line is as wide as drawn. The regular
weight is Inter Medium, as in the design: hinted Regular falls to 1 px stems at 17 px. Titles
(Inter Bold), the ChareInk7 serif faces, the big serif digits and the power symbol use the same
method.

The Metalio E-Ink 4 Plus does not use these faces. Its panel shows 16 grey levels, so its
interface is drawn from outlines at run time, at the exact pixel size, weight and letter-spacing
of each role (`src/components/OrbitInkType.h`, `src/UiFonts.cpp`), with smooth edges. Instrument
Sans is its interface face (Inter supplies the characters it lacks) and Newsreader its titles.
`lib/EpdFont/scripts/build-interface-outlines.py` cuts them from the variable fonts into
`lib/EpdFont/scalableFonts/interface/`. One bitmap face, `instrument_13_regular`, replaces them
when they cannot be opened.

The character coverage is unchanged (checked code point by code point against the previous
headers). The Hebrew fallback source, IBM Plex Sans Hebrew 1.2, is now kept in the repository
so the headers can be rebuilt; its files reproduce the previous headers byte for byte.

Regenerate the UI fonts with:

```sh
cd lib/EpdFont/scripts
bash convert-builtin-fonts.sh --ui-only
```

`fontconvert.py` keeps its previous behaviour when the new options are not given.

## Icons

The icon sources (OrbitInk, Lucide, Tabler) are drawn on a 24-unit grid and shown at 20 to
60 px. `scripts/generate_icons.py` now fits each icon to the pixel grid of every output size
before rasterising it (`scripts/icon_pixel_grid.py`):

- strokes become a whole number of pixels (2 px when the scaled stroke is over 1.25 px);
- end points sit on pixel edges (even strokes) or pixel centres (odd strokes), at a whole
  number of pixels from the middle of the drawing, so a symmetrical icon stays symmetrical;
  curve control points move with them, and half circles take a whole radius around their centre;
- where that middle falls between two pixels, the icon goes to the side that cuts no ink off
  and centres it best;
- the battery and its charging bolt were chosen pixel for pixel: `data-grid="corner"` in their
  SVG rounds each point from the corner instead;
- dots drawn as zero-length strokes become squares on the grid;
- a pixel is ink when the fitted shape covers at least half of it.

The Metalio's icons (`--levels`) keep their coverage in 16 levels instead, without that fitting,
and a black and white bitmap beside it.

Regenerate every icon header with `scripts/generate_all_icons.sh` (needs `rsvg-convert`,
Pillow and clang-format 21). `--legacy-raster` reproduces the previous, unfitted rendering.

The calendar icon's tabs were shortened by one unit (to y = 6) so they no longer touch the
header line at small sizes.

The few hand-drawn bitmap icons of the legacy themes (`afternoon.h`, `streak.h`, ...) have no
vector source and are already pixel art; they are unchanged.

## Measured cost

Measured on the generated headers (simulator builds) when both devices used Inter; icons keep
the same size.

| Device | Flash (fonts) | PSRAM (unpacked Inter faces) |
| --- | --- | --- |
| EEGO A4 | +0.8 KB (Inter pack +1,292 B after DEFLATE, other UI faces -532 B) | -2.6 KB (165,080 B instead of 167,656 B) |
| Metalio E-Ink 4 Plus | -1.3 KB (Inter pack -1,041 B, other UI faces -251 B) | -8.1 KB (231,654 B instead of 239,946 B) |

No change at run time: the renderer, its refresh modes and the drawing code are untouched.

## Generator inputs and asset identities

Recorded for ADR-0005 on 18 December 2026. An independent rebuild with these inputs gave
three of the faces byte for byte; the SHA-256 prefixes identify every generated header.

- Tools: freetype-py 2.5.1 over FreeType 2.13.2, fontTools 4.69.1, Python 3; icons:
  `rsvg-convert` (librsvg), Pillow, clang-format 21.
- Options: `--force-autohint --light-hinting --mono-threshold 6` for every UI face
  (`convert-builtin-fonts.sh --ui-only`).

| Source font | SHA-256 (prefix) |
| --- | --- |
| `Inter/Inter-Medium.ttf` | `8c883f63b2c4157d` |
| `IBMPlexSansHebrew/IBMPlexSansHebrew-Regular.ttf` | `614a3f5605a611a2` |
| `IBMPlexSansHebrew/IBMPlexSansHebrew-Bold.ttf` | `3e5978173c7aef16` |
| `Inter/Inter-Bold.ttf` | `30a5c45ec23a594a` |
| `Inter/Inter-BoldItalic.ttf` | `faef7d798934e94c` |
| `Inter/Inter-Regular.ttf` | `3e5f90a0138b38de` |
| `InstrumentSans/InstrumentSans-Variable.ttf` | `b24f181258481695` |
| `Newsreader/Newsreader-Variable.ttf` | `8a08d13f8a6c0d51` |
| `ChareInk7/ChareInk7-Bold.ttf` | `eb15d161bc3a502d` |
| `ChareInk7/ChareInk7-BoldItalic.ttf` | `46cbd0c18db49cea` |
| `ChareInk7/ChareInk7-Italic.ttf` | `423907cf74085ba5` |
| `ChareInk7/ChareInk7-Regular.ttf` | `1033d3f4a263530e` |

| Generated header | SHA-256 (prefix) |
| --- | --- |
| `all_faces.h` | `83c1c167d2d79824` |
| `caption_5_bold.h` | `b264ff6d265dbf89` |
| `display_19_bold.h` | `9503c8f6a518f537` |
| `instrument_13_regular.h` | `0024ddc8469f29bf` |
| `inter_10_bold.h` | `8c3463ebfac29b34` |
| `inter_10_regular.h` | `fe0bd801e0270787` |
| `inter_12_bold.h` | `08a53892d5807fe3` |
| `inter_12_regular.h` | `4f4cfb8983532d1a` |
| `inter_8_bold.h` | `25e680c51e3c8451` |
| `inter_8_regular.h` | `a384bbec2b5c6b09` |
| `serif_19_bold.h` | `3fb71843b82350a8` |
| `serif_digits_80.h` | `f69ab8915160240e` |
| `title_14_bold.h` | `cbfa84de05025b73` |
| `ui_symbols_10.h` | `c8ac46577b7a5b74` |
| `ui_symbols_14.h` | `59cc715c4932f299` |
