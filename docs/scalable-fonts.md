# Scalable fonts

On the EEGO A4, OrbitInk's built-in fonts (Bitter and Lexend Deca) are
scalable, so you can pick any size from 8 to 22 pt. You can also add your own
static TrueType (`.ttf`) and OpenType (`.otf`) fonts; the A4's PSRAM makes this
possible.

## Bitter resource pack

Lexend Deca is stored in the firmware. Bitter is not: it ships as a small
resource pack for the SD card, which frees 421 KB of firmware space for updates.
Bitter stays in the font list as a built-in choice.

1. Get the pack: the `orbitink-bitter-pack.zip` file published with each
   OrbitInk release, or build it from the source tree with
   `python3 scripts/build_bitter_pack.py <folder> --zip orbitink-bitter-pack.zip`.
2. Copy its `fonts` folder to the root of the SD card, so the card holds
   `/fonts/Bitter/Bitter-Regular.ttf`, `Bitter-Bold.ttf`, `Bitter-Italic.ttf` and
   `Bitter-BoldItalic.ttf` (the hidden `/.fonts/Bitter/` location works too). The
   pack also holds the font licence (`OFL.txt`). You can also upload the four
   files into a family named `Bitter` from the **Fonts** tab of the web interface.
3. Choose **Bitter** under **Settings > Reader > Font Options > Font Family**, or
   from the font picker while reading.

Nothing is downloaded automatically and no network is needed. If the pack is
missing, incomplete, unreadable or damaged, the reader shows the text in Lexend
Deca and keeps your Bitter choice: put the pack back and Bitter returns, with the
same page layout as before. The font list then shows "Bitter (SD pack missing)".
A `Bitter` folder is not listed a second time as a custom font. When the pack is
in use its four faces (421 KB) are held in PSRAM, so nothing is read from the
card while you turn pages.

## Add your own scalable fonts

1. Copy your `.ttf` or `.otf` files into a family folder on the SD card, such as
   `/fonts/My Font/`. The hidden `/.fonts/My Font/` location works too.
2. If you copied the files using a computer, put the SD card back and restart the
   reader so it finds them.
3. Choose the family from **Settings > Reader > Font Options > Font Family**, or
   from the font picker while reading.

You can also upload `.ttf` or `.otf` files through the **Fonts** tab in the reader's web
interface. See [SD Card Fonts](./sd-card-fonts.md) for how to open that interface.
No font conversion or separate files for each size are needed.

> [!NOTE]
> A "static" font file holds one fixed style, such as Regular or Bold. These are
> supported. "Variable" fonts (one file that holds many weights) and font
> collections are not.

For the full range of text styles, add all four files for a family: **regular**,
**bold**, **italic**, and **bold italic**. OrbitInk can use a family with fewer
styles, but missing styles may appear in another available style. If the files
are in a family folder, that folder's name appears in the font picker. Keep
scalable fonts and `.cpfont` files in separate family folders.

## Adjust the appearance

After selecting a custom `.ttf` or `.otf` family, open **TTF Rendering** under
**Settings > Reader > Font Options**, or from the in-book font menu. These
controls (such as **Hinting**, **Weight**, **Slant**, and **Stem Darkening**)
adjust how the letters look on the e-ink screen. Changes to a family apply to
all its styles and are remembered for that family. **Reset TTF Defaults** undoes
them. This option appears only for custom `.ttf` and `.otf` fonts; `.cpfont`
fonts do not use it.

Custom fonts use the same **8-22 pt** size choices as the built-in fonts. Changing fonts or
their appearance may make OrbitInk lay out the current book again, so page
positions can change. Your bookmarks and clippings remain saved.

## Supported files and limits

- Use static TrueType `.ttf` or OpenType `.otf` files. Variable fonts and font
  collections are not supported.
- Each file must be **2 MiB or smaller**, and the four files in one family must
  total **6 MiB or less**.
- If both `/fonts` and `/.fonts` contain the same family, the copy in
  `/.fonts` takes precedence.

If a font does not appear, check its file type and size, then restart the
reader. If the reader has too little free memory to open a
font, it may use a fallback font instead.

## Fonts embedded in EPUBs

Open a book, then open
the reader menu → Layout → Publisher fonts:

- **Off**: Use your selected reading font instead of the book's embedded fonts.
- **Ignore Body Font** (default): Use your selected reading font instead of the
  publisher's main body font. Allow other embedded fonts from the book. Text
  using the same family as the body also uses your selected reading font.
- **All Text**: Use the book's embedded fonts wherever specified and supported,
  with your selected reading font as the fallback.

Reader settings also provide the global default; a book's choice is saved
separately. Embedded Style must be enabled, and Light/Safe Mode keeps the
reader font.

The book must include supported fonts. A publisher font may be unavailable or
too large for the reader; in that case, your selected reading font is used.
If a book's typography looks wrong, try **All Text** or **Off**. Compact tables
continue to use your reading font.

Changing this option can make the reader prepare the book again. Your saved
reading position, bookmarks, and clippings are kept.
