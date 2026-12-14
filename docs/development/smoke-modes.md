# Simulator smoke modes

`scripts/run_simulator_smoke_test.py` runs the main app-flow smoke with no option, and one
feature check per mode option. This page says which modes the CI runs on each simulator,
and why the others do not run there. Status from a sweep of every mode on both simulators
(14 December 2026); a green here is a simulator result, never a device validation.

## Run by the CI

Both `ci.yml` (`eego-a4-simulator`) and `metalio.yml` (`metalio-4plus-simulator`) run the
main smoke and these modes:

- `release-notes`, `file-selection`, `time-picker`, `hyphenation`, `asset-downloads`
  (the A4 also runs `asset-downloads --asset-empty-catalog`).
- The "feature smoke modes" step: `sleep-screen-colors`, `custom-sleep-images`,
  `dictionary-hints`, `unicode-spaces`, `factory-flash`, `status-bar-lifecycle`,
  `wifi-transmit-power`, `image-display`, `tilt-settings`, `chapter-percentage`,
  `centered-status-bar`, `theme-calibration`, `receive-folder`, `dictionary`,
  `dictionary-paging`, `gesture-shortcuts`, `ruled-lines`, `text-darkness`,
  `font-recovery`, `reader-top-drawer`, `frontlight-sync`, `frontlight-layout`,
  `support-export`, `bookmarks`, `clipping-metadata`, `about`, `interval-layout`,
  `menu-orientation`, `home-swipe`, `home-themes`, and `file-browser-sync-return` with
  `--context-menu-sync-return file-browser` and `library`.
- A4 only: `touch-availability`, `status-bar-feature`.

## Not run by the CI

| Mode | Simulator | Why |
| --- | --- | --- |
| `screen-calibration` | both | Red on purpose: the OrbitInk status band ignores a vertical calibration over about 12 px (known limit of beta.2, fixed in beta.3). |
| `clipping-selection` | both | Red: the saved highlight is not counted once at the end of the selection flow. Under investigation. |
| `dictionary-dictzip` | both | Red: after the lookup history, the Go to Percent step finds the lookup history screen instead of the reader drawer. Under investigation. |
| `file-browser-sync-return` (drawer route, no option) | both | Red: Sync Book on an EPUB never opened ends on "Sync failed" before Wi-Fi (the KOReader sync cannot load the book without its cache). Under investigation. |
| `settings-back` | A4 | Red: the back zone check fails for one theme and orientation. Under investigation. |
| `touch-availability`, `settings-back` | Metalio | The script only accepts these modes on the A4 profile. |
| `status-bar-feature` | Metalio | Red: the global metric enlargement is smaller than the measured font lane. Under investigation. |
| `opds-catalog` | both | Unstable on the A4 ("toggle did not switch off" in 3 runs out of 6) and red on the Metalio (browsing position lost). Under investigation. |
| `bitmap-font-sizes`, `c3-font-sizes`, `font-cache-identity`, `cpfont-heading-sizes`, `font-size-book`, `font-browser-return`, `reader-font-layout` | both | Need SD font fixtures (`--font-dir`, `--font-family`) that the CI does not build. |
| `asset-snapshot`, `filename-font-*`, `*-captures` | both | Capture and fixture options, not checks of their own. |
