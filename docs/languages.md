---
title: Languages
nav_order: 11
---

# Languages

OrbitInk's interface is available in **English** and **French**, built into the firmware. Six
more languages can be downloaded: **German**, **Spanish**, **Italian**, **Dutch**,
**Portuguese (Brazil)** and **Portuguese (Portugal)**.

Open **Settings > System > Language and time > Language**. Choose a language of the list, or
**Download a language**, which connects to Wi-Fi and shows the languages available. The reader
restarts in the new language and needs no connection afterwards. A language marked **Update** has a
newer translation online.

A text not translated yet shows in English, and the What's New notes are always in English.
The languages are kept in `/.orbitink/languages` on the SD card: without that card, or after
its replacement, the reader starts in English until you download the language again. See the
[localization policy](development/localization-policy.md) for how translations are made.

The web portal is in English and French only. It follows the reader's language, in English
when the reader uses a downloaded one; the
**EN / FR** buttons in its sidebar (or its mobile menu) switch the portal alone and are
remembered by your browser.

Hyphenation packs help split long words at the end of a line. They follow the
book's language, independently of your menu language, and are not limited to
English and French.

## Hyphenation packs

English and French hyphenation are built in. **Hyphenation Packs** lists them as
**Built in** and shows what your firmware can download for other book languages. You can also install compatible packs from SD, even if they are
not in the download catalog. Finnish is available both over Wi-Fi and in the
release ZIP.

A book uses the pack for its own language, regardless of your menu language.
If a downloadable pack is missing, OrbitInk offers once per reading session to open
**Hyphenation Packs**. You can cancel and keep reading.

### Download and install

1. Open **Settings > Reader > Page Layout > Hyphenation Packs**.
2. Select a pack marked **Install**. If its file is already on SD, the reader
   installs that copy. Otherwise, follow the Wi-Fi screen to download it.
3. After the reader restarts to Home, reopen your book.

Installed packs offer **Update**, **Delete**, and **Cancel**. **Update** downloads
and reinstalls the pack. If you edited its SD file, you are asked before it is
replaced. English is always available and cannot be removed.

Downloaded packs come from the [OrbitInk-Assets](https://github.com/Springwip/OrbitInk-Assets)
repository, listed in a catalog signed with OrbitInk's key; the
reader refuses a catalog with any other signature. A release is only built when its packs are
online there. Versions from 2.1.0-beta.3 to 2.1.0-beta.10 download from OrbitInk's own site, which
keeps its files. Versions up to 0.1.0-beta.2 download from CrossInk BookOrbit's site
instead. Installing from SD does not depend on either.

### Install from SD

1. Download `orbitink-hyphenation-<version>.zip` from the
   [OrbitInk release](https://github.com/Springwip/OrbitInk/releases) that matches your
   firmware. Unzip it and copy just the `hyph-xx.cphyph` files you want from
   its `.orbitink/hyphenation` folder into the same folder on your SD card.
   Create it if it is missing. Show hidden files if you cannot see `.orbitink`.
2. Open **Settings > Reader > Page Layout > Hyphenation Packs**.
3. Select the pack marked **Install**. The reader installs it and restarts to
   Home; reopen your book afterward.

The [CrossPoint hyphenation asset archive](https://github.com/crosspoint-reader/crosspoint-assets/releases/expanded_assets/hyphenation-v1-d81cc50)
also has compatible [Danish](https://github.com/crosspoint-reader/crosspoint-assets/releases/download/hyphenation-v1-d81cc50/hyph-da.cphyph)
and [Finnish](https://github.com/crosspoint-reader/crosspoint-assets/releases/download/hyphenation-v1-d81cc50/hyph-fi.cphyph) packs.
Not every pack in that archive is compatible. Use the OrbitInk release ZIP
first; its extra packs are for SD installation and do not appear in Wi-Fi
downloads. The extra packs cover Albanian, Bulgarian, Catalan, Croatian,
Czech, Danish, Dutch, Galician, Icelandic, Kurmanji, Latin,
Lithuanian, Norwegian, and Slovenian.

The Kurmanji pack matches `ku` and the Norwegian pack matches `no`, not
`nb` or `nn`. Catalan words containing a middle dot (`l·l`) do not use
pattern hyphenation.

You can copy a compatible community or self-made pack to
`/.orbitink/hyphenation/hyph-xx.cphyph`. Replace `xx` with the lowercase
two-letter language code, which must match the code inside the file. The EPUB
should use that code (for example, `da` or `da-DK`). Use a
CPHY v1 pack of at most 256 KiB, with a minimum of 2 letters before and after
a break. Packs must use the
Latin or Cyrillic character ranges already supported by the reader's
hyphenation engine. A pack does not add a font or support for a new script.

Copying the file does not install it. Open **Hyphenation Packs** and select
**Install**; OrbitInk checks the filename and pack header when listing a
file, then verifies the full pack before installing it. The list shows up
to 16 local-only entries and keeps installed packs visible even if their SD
files are missing. You can install up to 10 packs, depending on their combined
size. Local-only packs are not available from the download screen. To replace
an installed local-only pack, copy the new file to the same path and select
**Update**. If the file is missing, you can still delete the installed pack.

Deleting an installed pack also restarts the reader. Its SD file stays available
for reinstallation. Removing or replacing an SD file alone does not change the
installed pack. To replace an installed pack from the download catalog with an
SD copy without Wi-Fi, delete the installed copy first, then select **Install**.

If a pack installs but doesn't seem to do anything, check that the EPUB's
language matches the pack and that **Hyphenation** is enabled under **Page
Layout** or in the book's **Layout** menu.

### Make a pack for another language

Start with a compiled trie from [Typst Hypher's `tries/` directory](https://github.com/typst/hypher/tree/main/tries).
The files there are Hypher tries, not installable packs. If you only have a
UTF-8 TeX pattern file, such as one from [CTAN's hyph-utf8 collection](https://ctan.org/pkg/hyph-utf8),
you need to compile it first. Do not rename a `.tex` or `.bin` file to
`.cphyph`.

To compile patterns yourself, use [Hypher's trie generator](https://github.com/typst/hypher/blob/d81cc506416bffef2a75ee2dc969d4b41bc36613/tests/generate.rs).
In a checkout of that revision, put your UTF-8 patterns under `patterns/`,
add the language and filename to the generator's `languages` array, and update
the array's length if you added an entry. Use `Latn` or `Cyrl` as appropriate
and use patterns intended for minima of 2 on both sides of a break.
With Rust installed, run these commands from the Hypher checkout:

```sh
rustc --edition 2021 --test -O tests/generate.rs -o hypher-generate
./hypher-generate --exact generate_code
```

The generator reads `\patterns{...}` blocks; it does not import separate
TeX exception lists. It writes `tries/xx.bin`, where `xx` is your language
code. Its test can report that files were outdated after rewriting them;
rerun it to check that the output is current.
Use [OrbitInk's SD pack script](../scripts/package_hyphenation_sd.py) to wrap
that trie as CPHY v1. From a OrbitInk checkout, run:

```sh
python3 scripts/package_hyphenation_sd.py xx /path/to/tries/xx.bin
```

Use the same code as the compiled trie. This command is for patterns intended
for 2/2 minima; it does not make a pack with different minima compatible.

Copy the result to the SD card and install it as described above. Try it
with an EPUB tagged for that language. If you share your pack, include
the original pattern source and any license notices required by its terms.

Keep the SD copies if you switch firmware versions. Older builds still read
their supported installed packs, but do not show local-only packs. If you change
any installed packs on an older build, reinstall your local-only packs from SD
when you return to a build that supports them.

Turn **Hyphenation** on under **Settings > Reader > Page Layout** to use automatic
hyphenation. Turning it off does not remove your packs. Hyphens already present
in a book's text still appear.

Books adjust automatically after a pack changes. You do not need to clear the
book cache, and your bookmarks and reading position are kept.

## SD cards and recovery

The EEGO A4 keeps
installed hyphenation packs in `/.orbitink/asset-cache.bin` on
SD. Keep this file on the card. You do not need to erase the reader to use hyphenation packs.

The hyphenation source files can be removed after installation,
but a replacement SD card needs its own installed packs. If installed packs stop
loading, OrbitInk falls back to built-in English and French hyphenation.

To recover a damaged installed-pack cache, remove only
`/.orbitink/asset-cache.bin`, then reinstall your hyphenation packs.
This resets installed packs without removing your books.

Normal firmware updates preserve installed packs. A full device erase, switching
firmware, or replacing the SD card may require reinstalling them.
