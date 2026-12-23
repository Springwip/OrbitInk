# Simulator smoke modes

`scripts/run_simulator_smoke_test.py` runs the main app-flow smoke with no option, and one
feature check per mode option. This page says which modes the CI runs on each simulator,
and why the others do not run there. Status from a sweep of every mode on both simulators
(14 December 2026); a green here is a simulator result, never a device validation.

## Run by the CI

Each simulator has two parallel jobs with separate working directories.
The UI job covers the main flow, feature modes and cover failures, plus the
dictionary prompt on A4. The integration job runs the remaining checks and
produces the Metalio gallery. Only UI jobs save the compiler cache.
Migration checks can stop at the first rendered Home frame when PERF is enabled.
The two journal checks still observe 35 seconds, including the 30-second flush.

Both `ci.yml` (`eego-a4-simulator`) and `metalio.yml` (`metalio-4plus-simulator`) run the
main smoke and these modes:

- `release-notes`, `file-selection`, `time-picker`, `detailed-trace`, `time-zone`, `hyphenation`, `asset-downloads`,
  `screen-calibration` (the A4 also runs `asset-downloads --asset-empty-catalog`). The
  calibration geometry check covers the OrbitInk screens only: since the single theme
  (beta.3 n° 4) no firmware shows the button screens on a touch panel, and the 2 px
  status text/back icon overlap the Metalio had there (list item n° 40) went with them.
- `metalio.yml` also runs `scripts/run_touch_only_smoke_test.py` (beta.3 n° 39): the 4 Plus
  simulator with `ORBITINK_SIM_DEVICE_KEYS=metalio-4plus` (simulator package step 16), the
  package's own 4 Plus key rule (BOOT, volume Up/Down, Power; the Home key stays), so Back,
  Left and Right are ignored from the keyboard and the script. It goes Library, a book (page
  turned by a tap and by volume Down), the reader menu and top drawer, BookOrbit, a Settings
  page and Home by touch only, and checks the refused keys change nothing.
- SIMP-a inventory (17/12, every Metalio smoke of the CI batch run once more with
  `ORBITINK_SIM_DEVICE_KEYS=metalio-4plus`): 55 of 57 pass unchanged, because they drive
  the activities from C++ rather than through the keys. The two others stay on the
  package's default keys, marked "A4 buttons". Passing this inventory does not show the
  screens can be used with the 4 Plus keys: only `run_touch_only_smoke_test.py` drives the
  screens through the 4 Plus keys and touch, as a user would.
  - `menu-orientation` checks that each of the four front buttons follows its remapping
    and the menu rotation. The 4 Plus has no front Back, Left or Right key, so the check has
    no 4 Plus meaning; its remaining keys are covered by `run_touch_only_smoke_test.py`.
  - `run_home_cover_failure_test.py` leaves the reader with Back to reach Home. Its subject
    (an unreadable cover on Home) does not depend on the keys, and leaving the reader for
    Home by touch is covered by `run_touch_only_smoke_test.py`.
- The "feature smoke modes" step: `sleep-screen-colors`, `custom-sleep-images`,
  `dictionary-hints`, `unicode-spaces`, `factory-flash`, `status-bar-lifecycle`,
  `wifi-transmit-power`, `image-display`, `tilt-settings`, `chapter-percentage`,
  `centered-status-bar`, `theme-calibration`, `receive-folder`, `dictionary`,
  `dictionary-paging`, `gesture-shortcuts`, `ruled-lines`, `text-darkness`,
  `font-recovery`, `reader-top-drawer`, `frontlight-sync`, `frontlight-layout`,
  `support-export`, `bookmarks`, `clipping-metadata`, `about`, `interval-layout`,
  `menu-orientation`, `home-swipe`, `home-themes`, `opds-catalog`, and
  `file-browser-sync-return` on its four routes: the reader drawer (no option, an EPUB
  never opened) and `--context-menu-sync-return file-browser`, `library` and `home-drawer`.
  The two menu routes open the book menu with a real finger held on the row
  (`addListRowLongPress`, row rectangles from `src/simulator/SimulatorRowRects.h`), then
  check the menu is open, the focus ring hidden and the pressed row still selected.
  `home-drawer` syncs from the drawer on Home, closes the book the sync opened, and checks
  that Home comes back without the drawer.
- `clipping-selection`, `dictionary-dictzip`, `status-bar-feature`,
  `touch-availability`, `wifi-list-focus` (Wi-Fi networks opened by touch: no focus
  ring, saved and secured status in words) and `list-focus` (option picker, OPDS servers,
  Settings Backups, book actions, Quick Actions and Nearby receive opened by touch: no ring,
  the first button only shows it, a suppressed Confirm picks nothing) on both.
- `series-search` (beta.3 n° 3) on both: generated volumes whose title and author do
  not name their series; a Library search and a Recently opened search find them by the
  series name, case folded, and a near name finds nothing. Volume 3 is missing and volume 4
  has two editions (one beside volume 2, one in another folder): the end of volume 2 offers
  both editions, each naming the missing volume 3, and no book twice (EOB-t).
- `reader-anchors DIR` (T-ANCHOR) on the A4: full jumps to a paragraph id and a `<span>`
  id of another chapter land on the page holding them, whether that chapter's cache is cold,
  half built or finished by a background prefetch; an unknown id opens the chapter start.
- `reader-prerender DIR` (T-PRE) on the A4: nine page turns forward and back in one chapter;
  each page shown from the page prerendered during the previous gray refresh has the same
  content area and the same two gray planes as an ordinary repaint of it, and at least six
  turns use a prerendered page. The simulator runs the idle work right after the refresh.

## Not run by the CI

| Mode | Simulator | Why |
| --- | --- | --- |
| `settings-back` | A4 | The check describes the tabbed Settings header of the Classic, Lyra and Minimal themes; the OrbitInk theme draws Settings and these screens with its own chrome, and fails it by design. An OrbitInk header check is due with the chrome work. |
| `settings-back` | Metalio | Same OrbitInk-theme failure as on the A4, and the check's header sizes (81 and 80 px) are the A4's: the Classic, Lyra and Minimal headers are taller on the Metalio. |
| `bitmap-font-sizes`, `c3-font-sizes`, `font-cache-identity`, `cpfont-heading-sizes`, `font-size-book`, `font-browser-return`, `reader-font-layout` | both | Need SD font fixtures (`--font-dir`, `--font-family`) that the CI does not build. |
| `asset-snapshot`, `filename-font-*`, `*-captures` | both | Capture and fixture options, not checks of their own. |
| `pagination-fingerprint` | both | Writes page hashes and judges nothing; `scripts/pagination_fingerprint.py` runs it over a corpus and compares two commits (see below). |

## Pagination fingerprints (beta.5)

Before a change to the HTML/CSS parser, the layout, hyphenation or the fonts, record the
pages of the corpus with the simulator of each commit and compare them:

```sh
pio run -e eego-a4-simulator                                  # commit A
python3 scripts/pagination_fingerprint.py run --out /tmp/fp-a
pio run -e eego-a4-simulator                                  # commit B
python3 scripts/pagination_fingerprint.py run --out /tmp/fp-b
python3 scripts/pagination_fingerprint.py compare /tmp/fp-a /tmp/fp-b
```

The corpus is `test/epubs/*.epub` (or EPUB paths given to `run`). Each page is laid out with
the two built-in reader families at 12 and 16 pt, in portrait and landscape, and gives one
line: the section's page count, a hash of the laid-out page (`Page::serialize`: elements,
positions, text, styles) and a hash of its rendered pixels. `compare` lists changed page
counts, pages whose layout changed, and pages whose pixels alone changed; it exits 1 when
anything differs. Two runs of the same build are identical. SD and TTF fonts are not covered
yet. This is simulator evidence only: it says nothing about the A4 panel or its timings.

## Screens compared twice

A smoke that compares two renders of a screen showing the clock (Home after a theme
change against a fresh Home, sleep screens across `goToSleep`, the publisher sleep page)
freezes the wall clock between them with `SimulatorWallClock::Freeze` or `freeze()` /
`thaw()` (`src/simulator/SimulatorWallClock.h`). The simulators link with
`-Wl,--wrap=time`, so every `time()` call reads the frozen value meanwhile; otherwise a
minute turning over between the renders fails the comparison. A new comparison of that
kind must freeze before its first render.

## `screen-calibration` and the renderer viewport (beta.3)

Since beta.3 a calibration wider than the device default moves and shrinks the renderer's
logical screen (see `docs/development/engineering-guide.md`). The mode checks bounds in
panel coordinates (logical + viewport offset). Changes made with that work, and why each
keeps the guarantee it replaced:

- **Status bar origin under the OrbitInk chrome.** The OrbitInk theme draws one fixed status
  band on every screen instead of the reader's calibrated row. The band reports its real
  text top, and every screen checked must report the same one (the first value seen is the
  reference). The previous check compared a value the chrome never drew. The hint-gutter
  block does not run under the chrome, which has no header status row of its own.
- **Header row on touch devices.** Touch devices have no top hint gutter. In portrait
  inverted the bar sits exactly its inset above the header: measured on the A4 at its default
  calibration (bar 10, header 16, inset 6) and at 32 px (the same inside the viewport). The
  check is now `bar == header - inset` on touch devices and `bar >= header` on button devices;
  the old `bar >= header` was false on touch at every calibration, the default included.
- **Full-screen dictionary.** Its header sits below the inverted-portrait hint gutter, so its
  header rule may run 6 px lower than the generic header band. The ink check runs on the
  whole screen as before; only the rows allowed to cross the side margins (solid rules) are
  taken from the dictionary's own header rectangle.
- **Edge snap (12 px).** FreeInkUI widens a touch target that ends within 12 px of a screen
  edge to that edge (`ensureMinTouchRect`, `EDGE_SNAP_PX`). Inside the viewport, list rows,
  keyboard keys and the OrbitInk back target therefore start at logical 0 or end at the
  logical bottom, exactly as they do at the default calibration (checked by running the
  original geometry). A touch there on the panel lands on the hidden border, which
  `tapToLogical()` maps back to that edge. Visible icons and text stay inside the calibrated
  edges and are still checked.
- **Time picker ink.** A rule drawn solid across the whole viewport (Minimal's header rule)
  may reach the viewport's side edges, as at the default calibration. Every other pixel stays
  32 px inside the panel.


## Scripted input timing (beta.3 FLK)

`CROSSPOINT_SIM_INPUT_SCRIPT` items are read by the simulator package, patched by
`test/integration/ci/patch_simulator_package.py` step 14:

- **One event per frame.** A press and its release, or two items written at the same
  millisecond, reach the firmware in successive frames, as on a device. The simulator logs
  `[SIMINPUT] same-ms events at N ms go to successive frames` for each such pair. An item
  that must share the frame of the event before it starts with `=`: `2500:POWER;=2500:UP`.
- **Frozen host.** A watchdog thread beats every 50 ms. When the whole process was frozen
  (a stopped or starved runner) while an event was due, the rest of the script moves later
  by the frozen time, so gaps and long presses keep their length:
  `[SIMINPUT] script delayed D ms at event E ms (total T ms)`. Scripted `TEXT` items move
  with it. Tests that check times read these lines (`scripts/test_chapter_shortcuts.py`).
  On CI each delay is also written to the job summary.
- **Failures** (exit code 86, `[SIMINPUT] FAIL: ...`): the firmware loop read no input for
  more than 1 s while an event was due (and the watchdog kept beating, so the host was not
  frozen); one frame used more than 1 s of main-thread CPU; more than 10 s of freezes in
  all. Product durations are measured from product marks (activity logs, `Page render
  ms`), never from the script clock.
- `ORBITINK_SIM_TEST_LOOP_STALL=busy:<ms>@<at>` or `sleep:<ms>@<at>` stalls the loop once,
  for `test/scripts/test_sim_input_timing.py` (CI, A4 simulator checks) only.
