# OrbitInk design system — proposal 01

> [!NOTE]
> Proposal 01 (R1) and the firmware implementation status below are kept as the record of lot 4c.
> The current visual reference is R3: [design system R3](interface-concept/design-system.md) and
> [screen index](interface-concept/README.md).

## Status and intent

Design-only reference for OrbitInk Next. No implementation, performance result or hardware validation is claimed. Preserve the current logo, name and “Your reading. In sync.” tagline, and retain all upstream credits and licenses. The visual direction is editorial, minimal, connected, and native to E-Ink: Swiss-inspired typography and functional restraint, not a copy of another product. The [concept gallery](interface-concept/history/r1/README.md) contains original vector mockups in French with fictional data.

## Display and density

- A4 portrait: 552 × 768. Metalio portrait: 684 × 1216. Use the device's actual drawable area, safe insets, rotation and touch capabilities; resolutions alone do not determine physical size or readable typography.
- Compact A4 by default: current book first, two key metrics, optional goal and a short status line. Other widgets belong on configurable pages, not in a crowded fixed dashboard. Keep the original fuller home as a comparison variant.
- Metalio: exploit additional height for other reading items or widgets, not indiscriminate scaling. Preserve the shared navigation and component semantics. Physical validation remains pending.
- Keep existing user-customizable BookOrbit layouts and widgets. Four top-level destinations (Home, Books, Stats, Settings) are a proposed navigation option, not a mandatory persistent bar on all screens. Evaluate compact navigation, hardware keys and gestures; no persistent navigation in the reader.
- Proposed A4 pixel tokens for first simulator pass: outer inset 24–28 px, grid steps 4/8 px, gaps 12–16 px, title 38–44 px, body 22–26 px, secondary 18–20 px, minimum actionable row height about 56–64 px. These are starting values, not measured accessibility guarantees. Increase touch areas without increasing decorative density; validate on the physical screen and with long French/PT2 strings. Use shared adaptive metrics; do not duplicate entire screens.
- Long titles may wrap to two lines; provide readable list mode, paging, and explicit truncation only where appropriate. Keep actions discoverable and scrollable. Avoid tiny captions, compressed controls and forced single-line labels.

## Visual tokens

Brand reference colors: Ink Black #202020, Paper White #F3F2ED, Graphite #626262, Silver #CCCCCC. Mockups use a slightly lighter paper preview (#FAFAF7); map these colors to the actual display's supported black/white or grayscale modes. Use full contrast for important text. Never rely on gray or color alone for state. No gradients, shadows, transparency effects or decorative animation in production. Do not simulate paper texture.

Typography: evaluate Inter for UI and IBM Plex Mono for numerical/diagnostic values, but prefer existing licensed font resources and tabular numerals if equivalent. Do not embed new full font families merely for branding. Reader fonts and user-selected layout remain independent. Audit font glyph coverage (EN/FR/PT2), flash, RAM and rendering costs before adopting a new typeface.

## Components

Reuse existing rendering primitives and theme metrics: headers, lists, action rows, focus, toggles, progress, dialog, tab/section selector, status icons, shelves, cover tiles and chart primitives. Make focus and selection unmistakable in one-bit rendering. Use shared monochrome strokes and simple paths; prefer existing icons or small generated bitmaps over a new icon library. Buttons: filled primary, outlined secondary, clear disabled state. Progress uses actual measurable progress; otherwise show a static indeterminate status, never fabricated percentages. Dictionary first indexing may show throttled progress and cancellation only when the underlying operation safely supports them. Preserve current dictionary definitions, formatting, history and sources; the example definition is illustrative, not a new dictionary entry or a request to fabricate lexical data.

## Screens

- Home: resume reading, progress, time left if known, weekly reading, streak, yearly goal. Compact default; richer optional customizable pages.
- Library: cover grid or existing list, on-device/in-progress/finished filtering; preserve author/series metadata and local browsing. Cover illustrations in concepts are placeholders.
- Remote catalog: BookOrbit collections, authors, series, SmartScopes, search and download state where supported; respect offline behavior and actual server API.
- Stats: clear week/month/year summaries, simple chart and factual metrics; do not invent server fields or page counts unavailable from current data.
- Reader menu: contextual panel, preserving the book position, full typography controls, chapter navigation, dictionary, annotations and sync. Avoid costly full-screen overlays; test partial refresh and button operation. The reading page itself is not redesigned.
- Dictionary: editorial headword and readable definition, source, history, switching; preserve long definitions, scroll/paging and lookup behavior. Do not require structured parts of speech/examples if unavailable.
- Settings: grouped categories, clear labels, discoverable existing controls; do not remove options merely to simplify visuals.
- Diagnostics: compact summary, measured battery/flash/RAM/PSRAM, VCOM status, sync and log state, accessible detailed page; no fake “healthy” state when data is unavailable. No automatic diagnostic logging enabled by design changes.
- Web portal: same identity, responsive CSS, local asset delivery, existing API and authentication boundaries. Mocked activity and update features are conditional on actual implementation and permissions; no external CDN or font requests.
- Boot, sleep, recovery, update, virtual keyboard and dialogs: audit for consistency; preserve recovery flow and custom sleep covers. These states require additional actual simulator captures after implementation; no finalized mockups for them yet.

## Lightweight architecture

The priority is functional stability and measurable efficiency, not cosmetic uniformity. No new GUI framework, no runtime SVG renderer, no browser UI stack in firmware, no decorative animation. The SVGs are repository design references only. Draw text, borders, charts and controls using existing primitives, and reuse the current cover cache and font cache. Avoid extra full-screen framebuffers and avoid unbounded allocations, synchronous SD or network access in render loops, and extra persistent writes. Keep refresh scope minimal and update progress only at a safe cadence; verify full/partial refresh quality and ghosting on hardware. Reuse existing metrics and hardware adapters; avoid device-specific copies of application screens. Preserve existing themes and settings unless removal is explicitly approved. Prefer incremental refactoring or an optional OrbitInk theme if the existing architecture makes that economical; decide after auditing code, not by assumption.

## Localization and accessibility

EN is the canonical source/fallback; maintain FR and PT2 (Português de Portugal, not PT Brazilian). All labels and accessibility-relevant status texts come from the existing translation system. Do not hardcode French mockup labels. Check every screen at longest supported translations, missing/corrupt resources, keyboard and hardware button navigation, selection/focus, and unavailable data. Preserve reading-language, dictionary, font and hyphenation capabilities independently of UI localization.

## Governance

This design-only branch is an isolated review reference. The implementation belongs in the active OrbitInk Next workflow after user approval, preferably within Reading Experience; avoid competing changes during current work. Transfer the design files only, not the branch README. No automatic merge into main/beta, no change to flash partition layout, and no claim of validated UI without simulator and hardware evidence. Keep README and change notes accurate for each branch. Maintain the personal, unsupported project policy and license notices.

## Firmware implementation status (OrbitInk Next)

Interface languages are English and French only (owner's decision, December 2026): the PT2
mentions in the proposal above no longer apply.

First pass, on the `develop/orbitink-next` branch, lot 4c. Checked in the simulator only;
nothing here is validated on a device yet.

| Element | In the firmware | Cost on the EEGO A4 |
| --- | --- | --- |
| UI typeface | Inter, already built in (8/10/12 pt on the EEGO A4, 11/14/16 pt on the Metalio). Its OFL licence is now kept next to its sources. | none |
| Numerals | Inter Bold figures subset (digits, `% + , - . / : < h m` and space, 21 glyphs): 20 pt on the EEGO A4, 28 pt on the Metalio. Digits, comma, period and colon are Inter's tabular forms (`tnum`, frozen into the converted font), so numbers keep their width; this saved 160 B on the EEGO A4. IBM Plex Mono was set aside: a second family for a few digits, at the same cost and with an equivalent result on E-Ink. A value with any other character falls back to the UI font. | 2,512 B for the whole first pass on the EEGO A4 (only the 20 pt subset is linked there); the 28 pt subset is about 3.3 KB on the Metalio; no RAM beyond 40 B of font objects |
| Tiles | The BookOrbit Home's tiles open with a rule across their top instead of a rounded box (1 px on the EEGO A4, 2 px on the Metalio). The selection ring is unchanged. | none |
| Current book | Light instead of a black card: cover, "Reading", title over two lines, author and chapter, then a progress bar with the percentage and the time left. | none |
| Compact Home | New built-in layout **Essentials**, now the default Home page: the current book, this week and the streak side by side, the yearly goal, the other books being read and the BookOrbit sync status at the foot. The previous fuller grid stays available as the **Home** layout; customized pages are not changed. | a few hundred bytes |

| Diagnostics Center | Summary of four figure tiles (battery, firmware slot, free RAM, free PSRAM) over the unchanged detailed list; bars only for a known whole, a dash for unavailable values, no "system healthy" banner. | 1,792 B, static RAM +16 B |
| Statistics | Default page: the week in big figures with the days charted, then records, year and highlight (existing "Reading" layout). No Week/Month/Year selector or week-on-week comparison: the Home does not compute them. | 96 B |
| Web portal | Overview on the portal Home: battery, library and BookOrbit cards, recent sync activity from the sync log. No sidebar (tabs kept), no events the device does not log. | 2,608 B, static RAM unchanged |
| BookOrbit catalog | Root: search row first, sections grouped (Books, Browse, On this device) with right-aligned counts; same list, same navigation. No 2×2 tile grid (two-dimensional navigation in a screen shared with paged listings) and no recent additions with a download button at the root. | 1,088 B, static RAM +8 B |
| Library | All / Not finished / Finished tabs under the sort row, active tab solid black; the existing finished-books filter gains a finished-only value. No "started" tab (not tracked by the filter), cover grid only where it already exists (recently opened, grid view). Touch only. | 816 B |

Not done yet: the four-destination navigation (kept as an option to evaluate),
reader menu, dictionary and settings screens. Each will be compared to its mockup with simulator captures before and after.
