# OrbitInk — Design system, beta.4

**Reading first · editorial · monochrome.** This is the normative visual direction for both targets, accepted as part of the reading-first revision of [RFC-0001](../project/rfc/0001-beta4-interface.md). It supersedes conflicting R3 values. The [native layout contract](technical-layouts/beta4.json) is the source of truth for affected screens; earlier SVG/JSON remain historical evidence or reference for unaffected content. The four new SVG sheets illustrate real layout states but use example data and substitute preview serif fonts; they are not firmware captures.

## Fixed appearance

| Token | A4 552×768 | Metalio 684×1216 |
| --- | ---: | ---: |
| Background / ink | #FFFFFF / #000000 | #FFFFFF / #000000 |
| Margin | 24 px | 30 px |
| Main gap | 12 px | 15 px |
| Header status separator y | 44 | 55 |
| Header title box y, h | 52, 56 | 64, 70 |
| Bottom bar top / height | 688 / 80 | 1117 / 99 |
| Row / normal action target | 76 px | 94 px |
| Settings compact row | 72 px | 89 px |
| Icon visual size | 26 px | 32 px |
| Small icon visual size | 20 px | 25 px |
| Every horizontal separator | 1 native px, solid black | 1 native px, solid black |
| Outline/button frame, missing-cover placeholder | 1 native px, solid black | 1 native px, solid black |
| Cover with artwork | 1 native px, solid black, on the picture's own edge: never around the slot, so no white band shows inside the frame (maintainer, 19/12/2026) | same |
| Active tab marker only | 40×3 px | 50×4 px (edge rounded) |
| Focus band | light grey (one pixel in four), inset 2 px; on a filled control a 2 px white outline | same |
| Button corner radius | 5 px | 6 px |
| Progress track | 7 px, white inside, 1 px black outline | 9 px, same |

All rule and outline positions are integer edges; fill exact pixel rectangles, no anti-aliased strokes, grays (except the focus band), gradients, shadows or variable opacity. Settings section rules and row separators must have **identical darkness and stroke width**. Hierarchy comes from whitespace, size and weight, never lighter rules or a thicker divider. Only selection/focus marker and actual progress filled segment have a special width. A white-on-black primary button is always solid, not dithered. Cover dithering remains the responsibility of the existing image pipeline. Do not use gray or dithering for text. Do not add decorative border boxes around groups.

## Revision of 24 December 2026 (2.1.0-beta.8)

Accepted by the maintainer, checked on the simulator, not on a reader yet. Where it differs from
the tables, the specifications or [beta4.json](technical-layouts/beta4.json), this section wins;
the exact positions are in the code (`OrbitInkUi`, `BookOrbitHomeLayout` and each screen).

Both readers:

- **Controls**: the segments become underlined tabs (Library, In progress, My reading). A
  secondary button has a small label; a primary or full-width one has the list title size.
- **Home**: the date under the title, the current book with a larger cover, the other books, the
  week's reading time and the finished books. The page dots share the sync line above the bar.
- **Library**: sort, status and grid/list on one line. The pages turn with buttons and a swipe.
- **BookOrbit**: sync state and button, the current book, recent additions, then Catalog and
  History side by side.
- **Quick settings** (the drawer pulled from the top): labelled light switch, step buttons beside
  each slider, labelled actions and Done.
- **Text panel**: outlined step buttons, then Text options and Done.
- **Menus**: a "…" menu, a choice and a confirmation are full pages (`MenuPage`), with a back
  arrow, one row per action under small group titles. In a book, "More actions" and its subpages
  hold every setting of the former tabs, which stay in landscape.
- **Update** and **Sync history**: one page of rows each, the current value or result at the right.
- **Series**: its name and reading order, one row per volume, then Continue the series. A number
  missing between two volumes has its own row, and the button looks for it in the catalog.
- **Sleep screen** with a fitted cover: the cover in its frame, "Asleep" under it.

| | EEGO A4 | Metalio E-Ink 4 Plus |
| --- | --- | --- |
| Typefaces | Inter and ChareInk7, bitmap faces in black and white | Instrument Sans (Inter for the characters it lacks) and Newsreader, also for book titles, the synopsis and My reading's total; outlines drawn at the exact pixel size of each role (`OrbitInkType.h`) |
| Greys | none, except covers in dots | 16 levels: surfaces, rules, shadows, covers and letter edges (`ToneLayer`); a complete black and white frame stays under them |
| Margin | 24 px | 42 px |
| Sizes that change | none | every role, in pixels: main title 64, section 37, row 30, metadata 26, note 23 |
| Library grid | 4 books per page | 6 books per page |
| Settings | three tabs: Reading, Connections, System | one scrolling list, three group titles over a rule |
| Book detail | cover beside the text | large centred cover above the text |
| Home, other books | one per row | two side by side |
| Reader menu actions | outlined buttons | rows with a rule |
| Active destination | marker above the icon | black pill behind the icon |

## Typography — one semantic font mapping

Use existing font source directory [builtinFonts/source](../../lib/EpdFont/builtinFonts/source/) and generated EpdFont families, never browser fonts, faux bold, mixed inherited theme defaults or font choice per activity. Role sizes are generator **point sizes at 150 ppi**, not physical panel ppi. Native em values are approximately point×150/72; generated glyph metrics govern actual ink.

| Semantic role | A4 | Metalio | Typeface / weight |
| --- | --- | --- | --- |
| Main screen heading | 19 pt (40 px em) | 24 pt (50 px em) | ChareInk7 Bold, dedicated UI heading |
| Book/series title in main detail | 14 pt (29 px) | 18 pt (38 px) | ChareInk7 Bold, dedicated UI book title |
| Section heading, list title | 12 pt (25 px) | 16 pt (33 px) | Inter Bold 700 |
| Body, synopsis, setting label | 12 pt (25 px) | 16 pt (33 px) | Inter Regular 400 |
| Button, link, group header | 10 pt (21 px) | 14 pt (29 px) | Inter Bold 700 |
| Metadata, status, small labels | 8 pt (17 px) | 11 pt (23 px) | Inter Medium 500 A4 trial / Regular 400 Metalio |
| Bottom destination | 10 pt (21 px) | 14 pt (29 px) | Inter Regular 400, active Inter Bold 700 |
| Key statistics | 19 pt (40 px) | 24 pt (50 px) | Inter Bold 700, tabular figures |

Current committed UI role IDs are SMALL_FONT_ID, UI_10_FONT_ID, UI_12_FONT_ID, DISPLAY_FONT_ID, TITLE_FONT_ID. In the audited baseline DISPLAY and TITLE are both Inter Bold. Introduce explicit serif heading/book-title roles without replacing the numeric Inter role or changing the EPUB font families. Use the bundled ChareInk7-Bold.ttf; keep glyph fallback and book metadata coverage. The Medium source is not present in the audited Inter source folder: recover the exact licensed audit source/weight and hash before generation, or propose a measured equivalent; never synthesize weight. The generator trial is vertical FreeType autohint, 40% mono coverage threshold, small A4 optical Medium, other sizes regular/bold as specified. Apply only to UI assets and verify on both targets per [ADR-0005](../project/adr/0005-interface-rendering.md); no global forced AA or reader font changes. Qualify white-on-black separately. The trial is not already shipped or a guarantee of actual panel quality.

Baseline for single-line text is y + round(0.69×box height) as recorded in the layout, never custom offsets per page. Multiline uses recorded first baseline and line step. Long labels use measured glyph widths, word/grapheme wrap and reflow; clip only at scroll viewport or explicit one-line ellipsis, not at a glyph edge. Preserve full title on detail and accessible focus text. Use translated string content EN/FR; don't locally shorten one language to disguise overflow. The JSON includes both strings, roles, rectangles, baselines, alignment and actions. Larger user UI settings reflow and scroll using the same roles rather than shrinking.

## Components, interaction and assets

- [Components](components.md), [Geometry](responsive-layouts.md), [Interactions](interactions.md), [Icons](icons/README.md), [Acceptance](visual-acceptance.md).
- Shared chrome and native widgets must be reused across activities. Screen-level custom painting cannot redefine typography, rules, icons or global coordinates. Full-screen reading, keyboards and modal surfaces are explicit exceptions, not alternate themes.
- Each icon has a semantic key and source path; see [manifest](icons/manifest.json). Build a single native monochrome variant for each needed size. Raster on native grid at 50% coverage, snap horizontal/vertical strokes and ends to pixel boundaries; aim for 2 px stems for main icon at both native sizes, no gray. Existing SVG geometry and added keys are the authoritative shape. Validate generated bitmaps at 1× and 4× nearest-neighbor; hand-correct merged calendar tabs and the info dot only if measured necessary, in the source/generator, not invisible runtime edits.
- New icons are provided for cloud synchronization, language/time, device, services, transfer, switch book and go-to. Inverse = white mask on black. No external icon family, emoji, or new generic icon invented by a screen.
- State grammar: outline normal, fill selected primary/segment, light grey focus band inset 2 px under black text (a cover keeps its outline), disabled outline plus explicit unavailable reason, error icon plus genuine recovery, offline cache timestamp. Distinguish active destination from focus and from pressed; no fake spinner or status.
- Preserve official branding assets and existing licenses. Do not use R3 moodboard logo. No runtime SVG renderer or additional full-screen frame buffer.

Any observed deviation from the contract is a finding with evidence. If geometry or font measurements prove it impossible, document the conflict, proposed smallest correction and affected targets, and obtain a design decision; do not freestyle a new layout. Implementation autonomy concerns feasibility, performance and correctness, not aesthetics.
