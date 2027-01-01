# EEGO A4 performance notes

This page records the performance work done for the EEGO Reader A4 (ESP32-S3, 8 MB
PSRAM, UC8279C 768x552 panel, GSLX680 touch, microSD on its own HSPI bus) and how to
measure it on a device. CrossPoint Reader, which pins the same `freeink-sdk` and the
same byte-identical `Uc8279cA4Driver`, served as the reference: every difference in
fluidity between the two firmwares comes from the application layer.

## What changed

| Area | Before | After | Where |
| --- | --- | --- | --- |
| Library index | Trusted only after a deep-sleep wake; every silent restart rescanned the card | Freshness token also carried across silent restarts (not after USB Drive) | `src/main.cpp` `restartWithSilentToken` |
| SPI lock | SD access waited for every panel waveform (0.3-1 s) | No SPI bus lock on the A4, whose SD has a dedicated host | `lib/hal/HalSpiBus.cpp` |
| Idle clock | 80 MHz after 1 s, 50 ms idle input wait | Touch builds: 3 s, then 20 ms waits (touch has no IRQ on the A4) | `lib/hal/HalPowerManager.h` |
| Network screens | Reboot into a minimal network boot, and another on leaving | A4 opens File Transfer, OPDS and the BookOrbit syncs in place when the internal heap has 100 KB free and a 40 KB block. The syncs also close in place under the same condition; the others still reboot on leaving | `src/network/NetworkInPlace.cpp` |
| Page load | Section file opened 2-3 times per turn | Visible/reference offsets read with the page (CrossPoint's approach) | `lib/Epub/Epub/Section.cpp`, `Page.h` |
| Status bar | Chapter title re-read from `book.bin` on each bar draw | Memoized per spine (CrossPoint's approach) | `EpubReaderActivity.cpp` |
| Lookahead | Next page loaded to prewarm glyphs, then discarded and reloaded | Kept in a one-page slot and reused (PSRAM builds) | `EpubReaderActivity.cpp` |
| BookOrbit highlights | Text read from SD on every render | Read once per spine visit | `EpubReaderActivity.cpp`, `ClippingStore` |
| Glyph cache | 512 slots / 512 KB shared by all faces, flushed whole when full | 4096 slots / 2 MB in PSRAM (fallback to old size), oldest-eighth ring eviction, kerning keyed by codepoints | `lib/ScalableFont/HalScalableFont.cpp` |
| Gray planes | LSB and MSB planes rendered in two page passes | One pass for text-only pages; any other write falls back to two passes (bit-identical output, native tests) | `GfxRenderer`, `GrayscalePlanes.h` |
| BookOrbit Home year | ~740 two-byte SD reads before first paint | Two bulk reads | `ReadingDailyMinutes`, `BookOrbitHomeStore` |
| Home entry | 10-14 `/.orbitink` probes per book, saved-item scans before first paint | Cache path resolved once; scans deferred | `HomeActivity.cpp`, BookOrbit theme |
| Covers | Re-decoded from SD on every grid move / Home page turn | Masked PSRAM region cache | `src/components/CoverRegionCache.*` |
| PSRAM thresholds | C3 limits everywhere | Catalog window 8 pages, file browser 2000 entries, dictionaries scanned once | catalog, file browser, settings |

Not changed, on purpose:

- The panel's 500 ms idle power-off: stock EEGO firmware behaviour; leaving the panel
  powered made static screens fuzz.
- Built-in Lexend/Bitter as flash bitmaps: scalable builds do not compile the bitmap
  faces, and they would need about 1.5 MB of flash where about 0.5 MB is free.
- The glyph scan pass before rendering: it also detects raster failures.
- Side-button page turns still fire on release when a long-press action is set
  (default: chapter skip). Set **Settings > Controls > side long press** to *Ignore*
  to turn pages on press.
- SDK display driver ideas (1 ms BUSY polling instead of 10 ms, powering the panel on
  as soon as input arrives) need an SDK change and belong upstream in `freeink-sdk`.

## Measuring on a device

Build and flash the debug environment, which enables `ORBITINK_PERF_TRACE`:

```sh
pio run -e eego_a4-debug -t upload
pio device monitor -b 115200
```

`eego_a4-debug` adds a 250 ms delay at boot so early USB serial lines are not lost;
leave it out of boot-time comparisons, or compare two debug builds. The SD Card
Firmware Update (`Settings > System`) also installs the debug build (it is also named `orbitink-eego_a4.bin`).
Relevant log lines:

- `[PERF] <Activity> first frame: onEnter=X ms, enter->frame=Y ms`: opening Home,
  Library, a book, Settings.
- `[PERF] <Activity> render: X ms`: every later frame, e.g. a selection move.
- `[ERS] Page render ms: preview=.. fonts=.. draw=.. display=.. total=..`: one reader
  page, with the panel time in `display`.
- `Wait complete: A4 refresh/power-on (N ms)`: panel waits from the SDK.
- `Network screen opens in place` / `needs a network boot`, then `closes in place` / `closes
  with a restart` for the BookOrbit syncs, with heap figures. `Not enough memory to sync in
  place` (or `to refresh`) means Wi-Fi left too little: the sync starts again from a network boot.
- `Glyph cache: ... pixel bytes, ... slots` at first reader entry.

To compare, flash a debug build of the previous firmware with the same trace commit
applied, repeat the same scenario (same book, same page, same theme), and compare the
medians of a dozen page turns and of three Home entries.

## Comparing two published versions

A published build measures enough by itself, without the debug build:

1. Install the version, then clear the files in **Settings > System > Diagnostics**, so they
   hold one version only.
2. Turn on the journal and the detailed trace, and run the same workload each time.
3. Download the diagnostics from the web portal, and put the files side by side:

```sh
python3 scripts/reader_metrics.py --table before.txt after.txt
```

It gives medians with their number of samples: first frame after a start, opening and redrawing
of each screen, card time, free and largest memory blocks, Wi-Fi, TLS and download times, sync
times, benchmarks and battery use. What a file does not hold is shown as "not measured".

The journal also holds what the table reads for memory and card writes, one line per event:

- `TLS memory`: free internal heap and largest block before and after the handshake of each new
  HTTPS connection, and the lowest point between the two, for the whole system.
- `Restart memory`: what a session leaves when the firmware restarts itself.
- `Network session memory`: the same around a Wi-Fi session that ends without a restart.
- `Memory guard <name>: refused`: work skipped or postponed because memory was short, logged once
  until the same guard accepts again.
- `SD writes`: files, bytes, calls and syncs asked of the card since the start, by family of files,
  written before each restart and each sleep. SdFat's own writes (folder entries, FAT) are not
  counted.
