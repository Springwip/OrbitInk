<div align="center">

<img src="assets/branding/orbitink-banner.svg" alt="OrbitInk — Your reading. In sync." width="100%">

# OrbitInk

**Branch `develop`: work in progress**

Personal E-Ink firmware · EEGO Reader A4 · Metalio E-Ink 4 Plus

</div>

---

> **This is the development branch.** It holds the OrbitInk Next program while it is being
> built: alpha, beta and release-candidate builds come from here. Only `main` and its
> stable releases are validated on a device.

## Purpose

OrbitInk is a strictly personal firmware for two readers, the EEGO Reader A4 and the
Metalio E-Ink 4 Plus, built around reading and synchronization with a self-hosted
[BookOrbit](https://github.com/bookorbit/bookorbit) server. It offers no support and seeks
no community.

OrbitInk Next adds features in six lots, in the order their technical dependencies call
for. Each lot is developed on `develop`, measured and documented.

## Branches and releases

| Branch | Role | Releases built from it |
| --- | --- | --- |
| `develop` | All work: features, fixes, optimizations, design, documentation, audits | `vX.Y.Z-alpha.N` (development), `vX.Y.Z-beta.N` (tests on the readers), `vX.Y.Z-rc.N` (release candidate), all GitHub pre-releases |
| `main` | Stable firmware only, fully validated; the default branch | `vX.Y.Z` |

Maturity is carried by tags and GitHub releases, never by branches, and no other branch is
created without the owner's approval. A release cycle runs:

1. **Alpha** from `develop` once the CI is green.
2. **Beta** from `develop` after a full technical validation, for the owner's tests on the
   readers. Work continues on `develop`; the tag freezes what is being tested.
3. **Release candidate** from `develop` after the owner validates the physical tests.
   `develop` then takes fixes only, until the final release.
4. **Final** release: the validated candidate is merged into `main` with the owner's
   approval, and `vX.Y.Z` is built from `main`.

Releases are built by GitHub Actions (**Compile Release**) from the exact commit they
are tagged on, with SHA-256 sums and debug files. Over-the-air updates read the releases,
not the branches: the **Stable** channel only sees final releases, the **Release
candidates** channel sees pre-releases too. The full process, including the emergency fix
procedure, is in [docs/cycle-de-developpement.md](docs/cycle-de-developpement.md) (French).

The interface design reference (R3) is in [docs/interface-concept](docs/interface-concept/README.md),
the planning references in [docs/vision](docs/vision/roadmap.md), and the Metalio
E-Ink 4 Plus read-only diagnostic tool in [tools/metalio-probe](tools/metalio-probe/README.md).

## Screens (R3 interface)

Every screen below is the current R3 interface, captured with the firmware's own renderer in
the simulators (`eego-a4-simulator`, panel 552×768, and `metalio-4plus-simulator`, panel
684×1216) on a demo card. The firmware draws the whole panel; captures taken before
12 December 2026 lack the outer 2 px of each edge (548×764 and 680×1212), which the
simulator package cropped to imitate a bezel and which OrbitInk's profiles no longer crop. These are simulator captures, not photos of a device. The per-screen comparison with
the R3 mockups is in [docs/orbitink-next/design/conformite-r3.md](docs/orbitink-next/design/conformite-r3.md).

**EEGO Reader A4**

<img src="docs/orbitink-next/images/r3/gallery-a4-en.png" alt="R3 screens on the EEGO A4 simulator, English" width="100%">
<img src="docs/orbitink-next/images/r3/gallery-a4-fr.png" alt="R3 screens on the EEGO A4 simulator, French" width="100%">

**Metalio E-Ink 4 Plus**

<img src="docs/orbitink-next/images/r3/gallery-metalio-en.png" alt="R3 screens on the Metalio E-Ink 4 Plus simulator, English" width="100%">
<img src="docs/orbitink-next/images/r3/gallery-metalio-fr.png" alt="R3 screens on the Metalio E-Ink 4 Plus simulator, French" width="100%">

**Web portal** (Chromium on the simulator's portal: desktop, tablet and mobile; R3 mockup,
previous portal, current portal)

<img src="docs/orbitink-next/images/r3/14-portal-desktop.png" alt="R3 web portal, desktop" width="100%">
<img src="docs/orbitink-next/images/r3/14-portal-mobile.png" alt="R3 web portal, mobile, with the menu open" width="100%">
<img src="docs/orbitink-next/images/r3/14-portal-i18n-desktop.png" alt="Web portal Overview in English and French, desktop" width="100%">
<img src="docs/orbitink-next/images/r3/14-portal-i18n-tablet-mobile.png" alt="Web portal Overview in English and French, tablet and mobile" width="100%">

The dictionary capture uses an English book and dictionary in both languages.

## Status of the six lots

Status words used below: **Planned**, **In development**, **Implemented**, **Automated
tests**, **Simulator** (checked with the firmware's real renderer in the simulator),
**Device** (checked on physical hardware), **In main**, **Released**.

| Lot | Scope | Status |
| --- | --- | --- |
| 1. OrbitInk Diagnostics | SD journal, Diagnostics Center, benchmarks, anonymized report, web portal | Implemented · Automated tests · Simulator. Device: pending |
| 2. BookOrbit Advanced | Offline library, sync engine, reading continuity, cloud settings | Implemented · Simulator (2a, 2b, 2c); 2d waits for a server endpoint |
| 3. Performance & Power | Measured comparisons, power presets | In development (3a implemented · Simulator; 3b waits for device measurements) |
| 4. Reading Experience | Reading profiles, timers, session summary, next volume, dictionary indexing progress, cancel and index at install, OrbitInk design system, R3 interface | In development (4a to 4j implemented · Simulator; R3 interface nearly complete, see below; named profiles planned) |
| 5. Firmware Management | Update channels, rollback, settings backup, compatibility checks, sync data check | Implemented (5a to 5f) · Automated tests · Simulator. Device: pending |
| 6. Audio (Metalio only) | Study and architecture of a native audiobook player tied to BookOrbit | Planned (study until the device arrives, early 2027) |

The full audit and technical roadmap (in French) is in
[docs/orbitink-next/feuille-de-route.md](docs/orbitink-next/feuille-de-route.md).

### Lot 1 — OrbitInk Diagnostics

Settings > System > Diagnostics.

| Feature | Status |
| --- | --- |
| Optional SD journal, off by default; level, size (256 KB, 1 MB or 4 MB over three rotating files), buffered writes, anonymization on by default | Implemented · Automated tests · Simulator |
| Start and sleep history with battery readings | Implemented · Simulator (no battery in the simulator) |
| Diagnostics Center: memory, firmware space, SD card, VCOM state, battery, BookOrbit sync state, last start, last benchmark | Implemented · Simulator |
| Reproducible benchmarks (SD, CPU, PSRAM, screen refresh) | Implemented · Simulator (host figures, not device figures) |
| Anonymized report; deletion of the diagnostics files | Implemented · Simulator |
| Web portal card, report generation and downloads | Implemented · Simulator |

Details, measurements and the device checklist:
[docs/orbitink-next/lot1-diagnostics.md](docs/orbitink-next/lot1-diagnostics.md).

<p>
</p>

### Lot 2 — BookOrbit Advanced

| Feature | Status |
| --- | --- |
| 2a. Download missing books: from any BookOrbit list (collection, SmartScope, series, author, shelf, search), fetch the books not yet on the card, up to 30 per run | Implemented · Simulator, against a mock BookOrbit server |
| 2b. Sync history on the device: the last 60 BookOrbit requests with outcome, local time and HTTP code | Implemented · Automated tests · Simulator |
| 2c. Reading continuity: a book downloaded from BookOrbit offers the position it was left at on another reader; tapped on the BookOrbit Home, it opens straight away | Implemented · Simulator, against a mock BookOrbit server. Home path: device check |
| 2d. Cloud settings | Planned; blocked on the server: BookOrbit has no device-settings storage. The endpoint it would need is specified in the lot document; local settings backup is part of lot 5 |

Details: [docs/orbitink-next/lot2-bookorbit.md](docs/orbitink-next/lot2-bookorbit.md).

<p>
</p>

### Lot 3 — Performance & Power

| Feature | Status |
| --- | --- |
| 3a. Battery use in the Diagnostics Center, report and web portal: drain per hour awake and per day asleep, computed from the power journal | Implemented · Automated tests · Simulator (display only: the simulator has no battery) |
| 3b. CPU frequency, Wi-Fi and SD optimizations, maximum-battery preset | Planned; each needs a before/after measurement on the EEGO A4 first |

Details and the measurement procedure:
[docs/orbitink-next/lot3-performance.md](docs/orbitink-next/lot3-performance.md).

### Lot 4 — Reading Experience

| Feature | Status |
| --- | --- |
| 4a. Next volume of the series on the end-of-book screen, from the Library index, wherever it is filed | Implemented · Simulator |
| 4b. Sleep timer in the reader menu: 15 to 90 minutes, or the end of the chapter | Implemented · Automated tests (menu catalog) · Simulator |
| 4c. Design system, first screen: compact BookOrbit Home (Essentials layout by default), Inter Bold figures for big numbers, rules instead of boxed tiles, light current-book card | Implemented, then redrawn to R3 (see Screens) |
| 4d. Dictionary indexing: progress bar during the first lookup, Back to stop, indexing right after a dictionary is chosen (settings or per book) or installed from the plugin catalog; validated lookup behaviour unchanged | Implemented · Automated tests · Simulator |
| 4e. Design system, Diagnostics Center: a summary of four figure tiles (battery, firmware slot, free RAM, free PSRAM) over the detailed list; a bar only where the whole is known, a dash where the value is unavailable | Implemented, then redrawn to R3 (see Screens) |
| 4f. Design system, Statistics: the default page shows the week in big figures with its seven days charted, then the records, the year and the highlight of the day | Implemented, then redrawn to R3 (see Screens) |
| 4g. Design system, web portal Overview: battery, library and BookOrbit summary cards and the recent sync activity from the device's sync log | Implemented, then redrawn to R3 (see Screens) |
| 4h. Design system, BookOrbit catalog root: search at the top, sections grouped under Books, Browse and On this device, counts right-aligned; Confirm on entry still opens the first section | Implemented, then redrawn to R3 (see Screens) |
| 4i. Design system, Library: All, Not finished and Finished tabs under the sort row, on every sort and on search, kept between visits (the existing finished-books filter, with a new finished-only value) | Implemented, then redrawn to R3 (see Screens) |
| R3 interface: every screen to the validated R3 design reference (`design/orbitink-interface` at e08d8d7, read only), EEGO A4 and Metalio, English and French | In development: foundations (fonts, icons, status band with three-segment battery, navigation bar, cards), Home, Library, BookOrbit catalog root, Statistics, reading panel, dictionary, annotations, Settings root, Diagnostics, firmware updates, keyboard, boot / sleep brand screen (new logo, SD card error) and web portal (sidebar, responsive menu, Overview, English and French) done · Automated tests · Simulator; final global review next ([conformity](docs/orbitink-next/design/conformite-r3.md)) |
| 4j. Session summary: after a book is closed, Home shows once the reading time, pages read, progress and time left of that session (Settings > System > Reading Stats > Session Summary, on by default) | Implemented · Automated tests · Simulator |
| Named reading profiles | Planned |

Details: [docs/orbitink-next/lot4-lecture.md](docs/orbitink-next/lot4-lecture.md).

### Lot 5 — Firmware Management

| Feature | Status |
| --- | --- |
| 5a. BookOrbit server compatibility in the Diagnostics Center, the report and the web portal, from the server's own `plugin/version` answer | Implemented · Automated tests · Simulator |
| 5b. Settings copy before each firmware update (OTA and SD card) and on demand, restorable from Settings > System > Settings Backups | Implemented · Automated tests · Simulator |
| 5c. Previous Version: boot the firmware kept in the other OTA slot after the same image checks as an update file (Settings > System) | Implemented · Simulator (screen only); the slot switch itself needs the device |
| 5c. Data compatibility with the previous version: settings, Home pages, caches, dictionary indexes and languages read back by `main` and again by this branch on the same card | Checked · Simulator (round trip with `main` 28defb8); see the lot 5 doc for what an older version drops |
| 5d. Caches of Removed Books: find the reading caches of books no longer on the card and free them, keeping progress, statistics and sync state (Settings > System > Files & Cache) | Implemented · Simulator |
| 5e. Update Channel (stable releases, release candidates, manual from the SD card) and What's New describing OrbitInk, with items per device | Implemented · Simulator |
| 5f. Check Sync Data: state of every BookOrbit sync file (intact, on its backup, unreadable), damaged or stale entries, and a repair that keeps all readable data (Settings > System > Diagnostics; also in the diagnostic report) | Implemented · Simulator |

Details: [docs/orbitink-next/lot5-firmware.md](docs/orbitink-next/lot5-firmware.md).

## Firmware space and removed features

To keep the R3 interface and the remaining lots within the OTA slot without losing a
feature the owner uses, these changes were made on this branch (each measured, details in
French in [docs/orbitink-next/optimisation-flash.md](docs/orbitink-next/optimisation-flash.md)):

| Change | Effect | Status |
| --- | --- | --- |
| Bitter reading font moved to the SD card (`/fonts/Bitter/`, pack built by `scripts/build_bitter_pack.py`); Lexend Deca stays built in and is used when the pack is missing or damaged | −419,712 B on the EEGO A4 | Implemented · Automated tests · Simulator |
| XTC books removed from both devices (reader, parser, menus, settings, portal); leftover `.xtc` files are ignored | −59,936 B | Implemented · Simulator |
| Five legacy themes removed (Lyra 3 Covers, Lyra Carousel, Cover Grid, Rounded Raff, Dashboard); Classic, Lyra, Minimal and BookOrbit kept | −46,720 B | Implemented · Simulator |
| OrbitInk (BookOrbit) theme by default on new installs; a removed theme moves to it once; rollback reads the setting back | +560 B | Implemented · Simulator |
| Lexend Deca and the Inter interface bitmaps stored compressed (lossless), unpacked into PSRAM; only the reading family in use stays resident | −192,624 B on the EEGO A4, about −250 KB on the Metalio | Implemented · Automated tests · Simulator. Device: PSRAM check pending |
| KOReader Sync re-enabled on both devices (progress sync with KOReader-compatible servers) | +21,200 B | Implemented · Simulator |

Kept on purpose (owner's decision): OPDS, BookOrbit, KOReader Sync, the web portal in the
firmware, the full TLS certificate bundle, current Inter glyphs, INFO logs, the SPIFFS
partition and the current partition table. Done during the audit: one printf engine (P9)
and removal of SD-card interface languages (P10, English and French stay built in), which
bring the EEGO A4 past 1 MiB of OTA headroom. Next cycle: a single TLS stack that verifies
every server. The move of internal data to `/.orbitink/` was dropped on 13 December 2026:
the legacy `/.crosspoint/` and `/.crossink/` folders stay.

## Measurements

Release builds compared with `beta` 3414592, measured in the build environment, not on a
device.

| | EEGO A4 | Metalio E-Ink 4 Plus |
| --- | --- | --- |
| Firmware image, `beta` | 6,017,808 B | 6,092,432 B |
| After lot 1 | 6,049,808 B (+32,000 B) | 6,125,760 B (+33,328 B) |
| After lot 2a | 6,052,320 B (+2,512 B) | not rebuilt yet |
| After lot 2b | 6,059,296 B (+6,976 B) | not rebuilt yet |
| After lot 2c | 6,060,592 B (+1,296 B) | not rebuilt yet |
| After lot 3a | 6,062,768 B (+2,176 B) | not rebuilt yet |
| After lot 4a | 6,064,000 B (+1,232 B) | not rebuilt yet |
| After lot 4b | 6,065,296 B (+1,296 B) | not rebuilt yet |
| After lot 5a | 6,068,208 B (+2,912 B) | not rebuilt yet |
| After lot 5b | 6,076,176 B (+7,968 B) | not rebuilt yet |
| After lot 5c | 6,081,440 B (+5,264 B) | not rebuilt yet |
| After merging `beta` (afd3915) | 6,083,584 B (+2,144 B, from `beta`) | not rebuilt yet |
| After lot 4c | 6,086,096 B (+2,512 B) | not rebuilt yet |
| After lot 4d | 6,091,488 B (+5,392 B) | not rebuilt yet |
| After lot 4e | 6,093,280 B (+1,792 B) | not rebuilt yet |
| After merging `beta` (5efe31b) | 6,135,744 B (+42,464 B, from `beta`: French built in, French hyphenation) | not rebuilt yet |
| Tabular figures (5193d8f) | 6,135,584 B (−160 B) | not rebuilt yet |
| After lot 4f | 6,135,680 B (+96 B) | not rebuilt yet |
| After lot 4g | 6,138,288 B (+2,608 B) | not rebuilt yet |
| After lot 4h | 6,139,376 B (+1,088 B) | not rebuilt yet |
| After lot 4i | 6,140,192 B (+816 B) | not rebuilt yet |
| After lot 5d | 6,145,312 B (+5,120 B) | not rebuilt yet |
| After lot 5e | 6,147,504 B (+2,192 B) | not rebuilt yet |
| After lot 5f | 6,156,528 B (+9,024 B) | not rebuilt yet |
| After lot 4j | 6,160,512 B (+4,000 B) | not rebuilt yet |
| After R3 foundations and Home | 6,209,392 B (+48,880 B: fonts 36,138 B, icons 1,956 B, components and Home) | not rebuilt yet |
| After R3 Library | 6,214,448 B (+5,056 B) | not rebuilt yet |
| After R3 catalog root | 6,221,008 B (+6,560 B), OTA headroom 332,592 B | not rebuilt yet |
| After new logo, R3 boot and sleep | 6,225,504 B (+4,496 B), OTA headroom 328,096 B | not rebuilt yet |
| After R3 Statistics | 6,230,912 B (+5,408 B), OTA headroom 322,688 B | not rebuilt yet |
| After R3 reading panel | 6,235,680 B (+4,768 B), OTA headroom 317,920 B | not rebuilt yet |
| After R3 dictionary | 6,239,344 B (+3,664 B), OTA headroom 314,256 B | not rebuilt yet |
| After R3 annotations | 6,244,272 B (+4,928 B), OTA headroom 309,328 B | not rebuilt yet |
| After R3 Settings root | 6,248,672 B (+4,400 B), OTA headroom 304,928 B | not rebuilt yet |
| After R3 Diagnostics | 6,253,552 B (+4,880 B), OTA headroom 300,048 B | not rebuilt yet |
| After XTC books removed from device builds | 6,194,976 B (-58,576 B), OTA headroom 358,624 B | not rebuilt yet |
| After R3 firmware updates screen | 6,199,472 B (+4,496 B), OTA headroom 354,128 B | not rebuilt yet |
| After Bitter moved to the SD card | 5,779,760 B (−419,712 B), OTA headroom 773,840 B | not rebuilt yet |
| After XTC support removed (reader, parser, menus, settings) | 5,778,400 B (−1,360 B), OTA headroom 775,200 B | not rebuilt yet |
| After 5 legacy themes removed | 5,731,680 B (−46,720 B), OTA headroom 821,920 B | not rebuilt yet |
| After OrbitInk default and removed-theme migration | 5,732,240 B (+560 B), OTA headroom 821,360 B | not rebuilt yet |
| After Lexend Deca stored compressed | 5,629,216 B (−103,024 B), OTA headroom 924,384 B | not rebuilt yet |
| After Inter interface bitmaps stored compressed | 5,539,616 B (−89,600 B), OTA headroom 1,013,984 B | not rebuilt yet |
| After KOReader Sync re-enabled | 5,560,816 B (+21,200 B), OTA headroom 992,784 B | not rebuilt yet |
| After R3 keyboard | 5,562,592 B (+1,776 B), OTA headroom 991,008 B | not rebuilt yet |
| After R3 SD card error and web portal | 5,568,080 B (+5,488 B: web pages 5,331 B gzip), OTA headroom 985,520 B | 5,592,562 B (static RAM 134,340 B) |
| After the bilingual web portal (English and French) | 5,582,528 B (+14,448 B: French dictionary 9,753 B and language runtime 1,349 B gzip), OTA headroom 971,072 B, static RAM unchanged | 5,607,086 B (+14,524 B), static RAM unchanged |
| After the R3 global review (BookOrbit catalog sections named in the reader's language) | 5,582,848 B (+320 B), OTA headroom 970,752 B, static RAM 129,376 B | 5,607,426 B (+340 B), static RAM 134,356 B |
| P9: one printf engine and one scanf engine instead of five (newlib wrappers, same output) | 5,550,048 B (−32,800 B), OTA headroom 1,003,552 B, static RAM 129,376 B | 5,580,538 B (−26,888 B), OTA headroom 973,062 B, static RAM 134,356 B |
| P10: interface languages no longer read from the SD card (English and French stay built in) | 5,503,120 B (−46,928 B), OTA headroom 1,050,480 B, static RAM 126,392 B (−2,984 B) | 5,533,918 B (−46,620 B), OTA headroom 1,019,682 B, static RAM 131,364 B (−2,992 B) |
| 0.1.0-alpha.1 field fixes and the coherence pass (one status band, OrbitInk sub-pages, dialogs and buttons, update channels) | 5,509,408 B (+6,288 B), OTA headroom 1,044,192 B, static RAM 126,440 B (+48 B) | 5,540,892 B (+6,974 B), OTA headroom 1,012,708 B, static RAM 131,420 B (+56 B) |
| OTA slot headroom (6,553,600 B slot) | 1,044,192 B | 1,012,708 B |
| Static RAM change since `beta` | +976 B (129,368 B used) | +552 B after lot 1; 134,340 B used now |

The diagnostics journal uses no memory while it is off; when on it takes 18.4 KB of PSRAM.
Lot budgets are set in the roadmap: the whole program must leave at least 300 KB of OTA
headroom on the EEGO A4, and lot 6 adds nothing to the EEGO A4 build.

## Languages

The interface supports English (reference and fallback) and French, both built in (from
`beta`). Every OrbitInk Next
string is translated into both before a lot is counted as done. The web portal is in
English and French too (owner's decision, 12 December 2026, part of R3): it follows the
reader's language, has an EN / FR switch, keeps English as reference and fallback, and
uses one shared French dictionary instead of copies of the pages
([localization policy](docs/development/localization-policy.md#web-portal)). Interface
translations are no longer read from the SD card: a YAML file in `/.crossink/languages/`
is ignored, and a language installed by an earlier firmware starts in English while its
installed copy stays for a rollback.

## Tests

Last full technical validation: 12 December 2026, before `0.1.0-beta.1`.

- Native suite (CTest): 2,634 of 2,634 pass; the 25 failures that already existed are
  fixed and explained in [docs/orbitink-next/tests-natifs.md](docs/orbitink-next/tests-natifs.md).
- Simulator smoke test passes on the EEGO A4 and Metalio E-Ink 4 Plus profiles.
- BookOrbit integration scenarios (real server in a container): 54 of 54 pass.
- Translation completeness (`scripts/check_translations.py`), screen action capacity
  (`scripts/test_ui_handler_capacity.py`), web portal translations
  (`scripts/test_web_i18n.py`).
- Both firmwares build; sizes are in the table above.
- The first alpha ran on the EEGO A4 (touch, reading); its field reports are fixed in
  `0.1.0-beta.1`, listed in the [audit report](docs/orbitink-next/audit-orbitink-next.md).
  Each lot document lists what must still be checked on a device.

## Next steps

1. `0.1.0-beta.1` (built on the former `beta` branch, b22ec18) for the maintainer's tests on the EEGO A4.
2. `0.1.0-beta.2`: catalog tiles and real covers in Recently added, the diagnostics
   journal without levels (4 MB, one anonymized download), the FreeInk SDK update for
   the A4's gray levels, the per-book statistics page in the OrbitInk design.
3. Next cycle: TLS security (one verified TLS stack), series and reading continuity
   (roadmap section 12), and the groundwork of roadmap section 13 (multi-device update
   selection, inherited-feature review, device measurements). Then named reading
   profiles, the Classic / Lyra / Minimal themes folded into OrbitInk, the lot 6 study and
   lot 3b once device measurements exist.

## Building

PlatformIO environments: `eego_a4`, `eego_a4-debug`, `metalio_eink4plus` (experimental, must not be
flashed before the Metalio on-arrival checks), `eego-a4-simulator`, `metalio-4plus-simulator`. See
[docs/development/getting-started.md](docs/development/getting-started.md).

Do not install development builds on a reader you depend on; use a release.

## Licensing

OrbitInk is distributed under the MIT license in [LICENSE](LICENSE). It builds on the
projects credited, with their copyright notices and third-party attributions, in
[NOTICE.md](NOTICE.md). OrbitInk is an independently maintained personal project and is not
affiliated with BookOrbit.

---

<div align="center">

**ORBITINK**

*Your reading. In sync.*

</div>
