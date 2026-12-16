# Simulator smoke modes

`scripts/run_simulator_smoke_test.py` runs the main app-flow smoke with no option, and one
feature check per mode option. This page says which modes the CI runs on each simulator,
and why the others do not run there. Status from a sweep of every mode on both simulators
(14 December 2026); a green here is a simulator result, never a device validation.

## Run by the CI

Both `ci.yml` (`eego-a4-simulator`) and `metalio.yml` (`metalio-4plus-simulator`) run the
main smoke and these modes:

- `release-notes`, `file-selection`, `time-picker`, `detailed-trace`, `time-zone`, `hyphenation`, `asset-downloads`
  (the A4 also runs `asset-downloads --asset-empty-catalog` and `screen-calibration`).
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
| `screen-calibration` | Metalio | The A4 runs it in `ci.yml` since beta.3. On the Metalio the Classic, Lyra and Minimal headers are taller and their status text touches the back icon by 2 px at every calibration (list item n° 40, with the single-theme work). |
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

