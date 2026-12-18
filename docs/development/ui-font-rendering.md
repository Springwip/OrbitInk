# UI font and icon rendering (1-bit)

Status: implemented for 2.1.0-beta.4, checked in the simulator (EEGO A4 and Metalio E-Ink 4
Plus, French and English). Not yet validated on a device.

The interface draws its text and icons in black and white (1 bit per pixel). This page
explains how the built-in UI fonts and the icons are rasterised, and how to regenerate them.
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

The 8 pt small font of the EEGO A4 (`inter_8_regular`) is drawn from Inter Medium: hinted
Regular falls to 1 px stems at that size. Titles (Inter Bold), the ChareInk7 serif faces, the
big serif digits and the power symbol use the same method.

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
- end points sit on pixel edges (even strokes) or pixel centres (odd strokes), curve control
  points move with them, half circles keep a round shape;
- dots drawn as zero-length strokes become squares on the grid;
- a pixel is ink when the fitted shape covers at least half of it.

Regenerate every icon header with `scripts/generate_all_icons.sh` (needs `rsvg-convert`,
Pillow and clang-format 21). `--legacy-raster` reproduces the previous, unfitted rendering.

The calendar icon's tabs were shortened by one unit (to y = 6) so they no longer touch the
header line at small sizes.

The few hand-drawn bitmap icons of the legacy themes (`afternoon.h`, `streak.h`, ...) have no
vector source and are already pixel art; they are unchanged.

## Measured cost

Measured on the generated headers (simulator builds); icons keep the same size.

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
| `ChareInk7/ChareInk7-Bold.ttf` | `eb15d161bc3a502d` |
| `ChareInk7/ChareInk7-BoldItalic.ttf` | `46cbd0c18db49cea` |
| `ChareInk7/ChareInk7-Italic.ttf` | `423907cf74085ba5` |
| `ChareInk7/ChareInk7-Regular.ttf` | `1033d3f4a263530e` |

| Generated header | SHA-256 (prefix) |
| --- | --- |
| `all_faces.h` | `228b5f60837fa3a0` |
| `display_19_bold.h` | `429329571a1d3e35` |
| `display_24_bold.h` | `82cece9d300f3a81` |
| `inter_10_bold.h` | `ba3d5f1051498fa2` |
| `inter_10_regular.h` | `081377d30f64e50c` |
| `inter_11_regular.h` | `e472be1b5fffb1c1` |
| `inter_12_bold.h` | `08a53892d5807fe3` |
| `inter_12_regular.h` | `ecb09d6deaedcca2` |
| `inter_14_bold.h` | `0b479d47635cc02d` |
| `inter_14_regular.h` | `456588688c206425` |
| `inter_16_bold.h` | `e08b71cc52d44d42` |
| `inter_16_regular.h` | `924f7e2b89092894` |
| `inter_8_regular.h` | `e769a70426373a04` |
| `serif_12_italic.h` | `4a47d7455a14bd5f` |
| `serif_16_italic.h` | `cd40adfcf55f9f9d` |
| `serif_19_bold.h` | `b4f60bab97853e1a` |
| `serif_24_bold.h` | `fcdb692f5987bd4a` |
| `serif_digits_112.h` | `14d4ed4931548085` |
| `serif_digits_80.h` | `f69ab8915160240e` |
| `title_14_bold.h` | `f7df2e886c902fc6` |
| `title_18_bold.h` | `d731be943661d835` |
| `ui_symbols_10.h` | `c8ac46577b7a5b74` |
| `ui_symbols_14.h` | `59cc715c4932f299` |
