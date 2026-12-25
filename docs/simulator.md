---
title: Simulator
nav_order: 15
---

# Development Device Simulator

OrbitInk can run in the [CrossPoint simulator](https://github.com/uxjulia/crosspoint-simulator), which renders the e-ink display in an SDL2 window. Use it for quick sanity checks without flashing firmware every time.

## EEGO A4 profile

`eego-a4-simulator` is the reference simulator environment: the host tests, the smoke test and the BookOrbit integration scenarios run on it. It builds the firmware as the EEGO Reader A4 sees it:

- `FREEINK_DEVICE_EEGO_A4=1`, every Xteink device flag at 0, and the A4's capabilities: ESP32-S3 with PSRAM, touch, the Home key, frontlight with warmth, clock, battery gauge and USB Drive;
- the 768 × 552 panel (552 × 768 in portrait), with the A4's screen insets and corner clearances;
- the A4's scalable fonts and its `eego_a4` firmware device type.

The simulator package (pinned in `platformio.ini`, today upstream `d32dbe7`) does not know the A4. `test/integration/ci/patch_simulator_package.py` adds the board to the fetched copy; the pin and the patcher move together, since the patcher's anchors follow the pinned layout. The package's own Metalio E-Ink 4 Plus profile is not used: `metalio-4plus-simulator` keeps the A4 profile on the 4 Plus panel. It is idempotent (a no-op once applied) and also upgrades a package patched by an earlier version of its directory-order shim; anything else it cannot recognise stops with a message to reinstall the package. `test/integration/ci/test_patch_simulator_package.py` checks both on a fresh install, before the patcher runs. The patched simulator lists folders like a FAT card (existing entries keep their slot, a new one takes the first free slot); `CROSSINK_SIM_DIR_ORDER=reverse` or `shuffle:<seed>` orders entries first seen together otherwise (by default they are ordered by name, never by host timestamps, so the order is the same on every machine), and `CROSSINK_SIM_DIR_ORDER_LOG=1` prints each slot assignment (`[SIMDIR]` lines):

```sh
pio pkg install -e eego-a4-simulator
python3 test/integration/ci/patch_simulator_package.py eego-a4-simulator
pio run -e eego-a4-simulator -t run_simulator
```

The physical A4 has only the two page buttons, Power and the touchscreen. The simulator still maps the keyboard's Back, Confirm, Left and Right keys, which the test scripts use for navigation; check touch flows with taps (`TAP:x,y` in an input script, in portrait pixels). A `TEXT:value` item types `value` into the on-screen keyboard open at that time and confirms it (values may contain `:` but not `;`); a value due while no keyboard is open waits for the next one.

## Platform Support

On Linux/WSL, install SDL2, OpenSSL and wolfSSL, and pass the link flags CI uses:

```sh
sudo apt install libsdl2-dev libssl-dev libwolfssl-dev pkg-config
PLATFORMIO_BUILD_FLAGS="-lcrypto -Wl,--allow-multiple-definition" pio run -e eego-a4-simulator
```

On macOS (Apple Silicon), install `sdl2` with Homebrew. Native Windows is not supported; use WSL.

## Setup

Place EPUB books in `./fs_/books/` relative to the project root. That maps to the SD-card `/books/` path on device.

## Keyboard Controls

| Key | Action |
| --- | --- |
| Up / Down | Page back / forward (the A4's page buttons) |
| Left / Right | Left / right buttons (simulator only on the A4) |
| Return | Confirm / Select (simulator only on the A4) |
| Escape | Back (simulator only on the A4) |
| P | Power |
| H | Home key (tap to go Home; hold for 700 ms to toggle the reader menu) |

The mouse drives the touchscreen.

## README Gallery

The screenshots in the README's Screenshots section (`docs/images/screenshots/`) come from this
profile, and those whose name starts with `metalio_` from `metalio-4plus-simulator`. To regenerate
them after a UI change:

```sh
pio run -e eego-a4-simulator   # after test/integration/ci/patch_simulator_package.py eego-a4-simulator
python3 scripts/readme_gallery.py          # only the images README.md shows
pio run -e metalio-4plus-simulator         # same preparation; then its images, from the same card
ORBITINK_SIM_ENV=metalio-4plus-simulator python3 scripts/readme_gallery.py --reuse-card
python3 scripts/readme_gallery.py --down   # remove the throwaway BookOrbit server
```

The script starts a private BookOrbit server with Docker (the integration suite's compose file,
project `orbitink-gallery`, port 3999), seeds it with the invented books of
`scripts/readme_gallery_data.py`, lets the firmware sync its Home from it, fills in the reading
figures a fresh server lacks, then plays one input script per screen under `xvfb-run`. The web
portal is captured with Node Playwright. `--reuse-card --only <shot>` retakes one screen from the
last reference card. Everything shown is fictional and drawn by the firmware itself. EEGO A4 images
are saved with each pixel doubled, so that browsers keep them sharp; show them 276 px wide.

`docs/images/screenshots/` holds only the images both READMEs show. The other screens and
`--language` captures are work captures: they need `--out` with a folder outside the repository.
CI runs `python3 scripts/readme_gallery.py --check`, which compares the two READMEs, the shots and
the folder without a simulator.

## Cache Note

On first open of an EPUB, an **Indexing...** popup appears while the section cache is built in `.orbitink/`.

If rendering looks stale after a code change, delete `./fs_/.orbitink/` to clear simulator caches.
