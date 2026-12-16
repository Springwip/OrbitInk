# Simulator smoke modes

`scripts/run_simulator_smoke_test.py` runs the main app-flow smoke with no option, and one
feature check per mode option. This page says which modes the CI runs on each simulator,
and why the others do not run there. Status from a sweep of every mode on both simulators
(14 December 2026); a green here is a simulator result, never a device validation.

## Run by the CI

Both `ci.yml` (`eego-a4-simulator`) and `metalio.yml` (`metalio-4plus-simulator`) run the
main smoke and these modes:

- `release-notes`, `file-selection`, `time-picker`, `detailed-trace`, `time-zone`, `hyphenation`, `asset-downloads`
  (the A4 also runs `asset-downloads --asset-empty-catalog`).
- The "feature smoke modes" step: `sleep-screen-colors`, `custom-sleep-images`,
  `dictionary-hints`, `unicode-spaces`, `factory-flash`, `status-bar-lifecycle`,
  `wifi-transmit-power`, `image-display`, `tilt-settings`, `chapter-percentage`,
  `centered-status-bar`, `theme-calibration`, `receive-folder`, `dictionary`,
  `dictionary-paging`, `gesture-shortcuts`, `ruled-lines`, `text-darkness`,
  `font-recovery`, `reader-top-drawer`, `frontlight-sync`, `frontlight-layout`,
  `support-export`, `bookmarks`, `clipping-metadata`, `about`, `interval-layout`,
  `menu-orientation`, `home-swipe`, `home-themes`, `opds-catalog`, and
  `file-browser-sync-return` on its three routes: the reader drawer (no option, an EPUB
  never opened) and `--context-menu-sync-return file-browser` and `library`. Both menu
  routes open the book menu with a real finger held on the row (`addListRowLongPress`,
  row rectangles from `src/simulator/SimulatorRowRects.h`), then check the menu is open,
  the focus ring hidden and the pressed row still selected.
- `clipping-selection`, `dictionary-dictzip`, `status-bar-feature`,
  `touch-availability`, `wifi-list-focus` (Wi-Fi networks opened by touch: no focus
  ring, saved and secured status in words) and `list-focus` (option picker, OPDS servers,
  Settings Backups, book actions, Quick Actions and Nearby receive opened by touch: no ring,
  the first button only shows it, a suppressed Confirm picks nothing) on both.

## Not run by the CI

| Mode | Simulator | Why |
| --- | --- | --- |
| `screen-calibration` | both | Red on purpose: the OrbitInk status band ignores a vertical calibration over about 12 px (known limit of beta.2, fixed in beta.3). |
| `settings-back` | A4 | The check describes the tabbed Settings header of the Classic, Lyra and Minimal themes; the OrbitInk theme draws Settings and these screens with its own chrome, and fails it by design. An OrbitInk header check is due with the chrome work. |
| `settings-back` | Metalio | Same OrbitInk-theme failure as on the A4, and the check's header sizes (81 and 80 px) are the A4's: the Classic, Lyra and Minimal headers are taller on the Metalio. |
| `bitmap-font-sizes`, `c3-font-sizes`, `font-cache-identity`, `cpfont-heading-sizes`, `font-size-book`, `font-browser-return`, `reader-font-layout` | both | Need SD font fixtures (`--font-dir`, `--font-family`) that the CI does not build. |
| `asset-snapshot`, `filename-font-*`, `*-captures` | both | Capture and fixture options, not checks of their own. |

## Screens compared twice

A smoke that compares two renders of a screen showing the clock (Home after a theme
change against a fresh Home, sleep screens across `goToSleep`, the publisher sleep page)
freezes the wall clock between them with `SimulatorWallClock::Freeze` or `freeze()` /
`thaw()` (`src/simulator/SimulatorWallClock.h`). The simulators link with
`-Wl,--wrap=time`, so every `time()` call reads the frozen value meanwhile; otherwise a
minute turning over between the renders fails the comparison. A new comparison of that
kind must freeze before its first render.
