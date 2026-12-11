# Changelog

All notable changes to OrbitInk are documented here. OrbitInk follows
[Semantic Versioning](https://semver.org): pre-releases are numbered
`-alpha.N`, `-beta.N` and `-rc.N`, in that order, before each final release.

The development line that preceded OrbitInk is archived in
[docs/history/crosspoint-bookorbit-changelog.md](docs/history/crosspoint-bookorbit-changelog.md).

## [Unreleased]

### 0.1.0-alpha.1 (in preparation)

First OrbitInk build for the EEGO Reader A4. Reading, BookOrbit synchronization,
statistics and EEGO A4 optimizations are unchanged from the last CrossPoint BookOrbit
build.

#### Added

- OrbitInk identity: the OrbitInk mark and name on the boot and sleep screens, the
  signature "Your reading. In sync." on the sleep screen, and the OrbitInk web portal
  header, footer and page titles.
- The vector logo and its monochrome variants in `assets/branding/`.
- An EEGO Reader A4 simulator profile (`eego-a4-simulator`: 768 × 552 panel, touch and
  Home key, frontlight, clock, USB Drive, the A4's screen insets). The BookOrbit
  integration tests, the smoke test and CI now run on it instead of the Xteink X4
  profiles.
- French is built into the firmware next to English: it needs no download and always
  matches the installed version.
- French hyphenation is built in, so French books hyphenate without a pack download.
  With Hyphenation on, their pages are laid out again once when first opened.

#### Changed

- Check for Updates reads OrbitInk's public releases and installs only files named
  `orbitink-<device>*.bin`, so no firmware from another project can replace OrbitInk.
- Version numbers follow SemVer from `0.1.0-alpha.1`. Alpha, beta and release-candidate
  builds are published as pre-releases and are offered only when Include Release
  Candidates is on.
- The setup hotspot is named `OrbitInk`, the portal answers at `http://orbitink.local/`,
  and routers list the reader as `OrbitInk-<MAC>`.
- An SD-card translation that lacks a text now shows the built-in French before
  falling back to English.

#### Removed

- Online language downloads (Download Languages, and the What's New offer to update a
  language): English and French are built in. Hyphenation pack downloads are unchanged.
- Interface languages other than English and French. Book languages, dictionaries,
  hyphenation and fonts are unchanged. A reader set to another language keeps its
  installed pack while it matches the firmware, and otherwise shows English.
- The read token compiled into update-capable builds: OrbitInk's releases are public.
- Firmware for the Xteink X3/X4 is no longer built or released, so an X3 or X4 stops
  receiving updates. The build configurations for the X4 Pro, X4 Classic, Seeed
  reTerminal Sticky and BOOX Picco are removed as well, and so is the code compiled only
  for those devices and for the X4 and X4 Pro, with the `simulator` and
  `x4-pro-simulator` environments: the tests now run on the EEGO A4 simulator profile.
  OrbitInk targets the EEGO Reader A4, with the Metalio E-Ink 4 Plus in preparation.
- Repository material OrbitInk does not use: the community funding and issue templates,
  the unpublished documentation website (`site/`), the Nix development shell, the
  font-release workflow that published to another project's storage, a duplicate copy
  of the Noto Sans Symbols 2 source font, and unreferenced documentation images. The
  user documentation now describes the EEGO A4 only.

#### Fixed

- EEGO A4: the screen's VCOM voltage is now the median of three measurements taken
  as the reader goes to sleep (FreeInk SDK). Until three are recorded, the first sleeps
  take about 9 seconds longer, behind the "Entering sleep" message; afterwards wakes and
  sleeps never wait for a measurement. Before, a single reading taken at the first wake
  was kept for good, and a failed one left the panel on the stock value that blurs
  static pages on some panel batches.
- Reading: closing a dictionary definition no longer re-indexes the chapter when the
  reader's font sizes can be restored (CrossInk #1001).
- File Transfer: uploads fall back to the regular route when an HTTPS proxy blocks the
  WebSocket, and **Optimize & Upload** repairs common malformed EPUB markup that stops a
  book from indexing (CrossPoint #4684, #4686 via CrossInk).
- Plugins: network requests before sleep are capped, failed requests and sign-in retries
  included, so remaining events wait for the next connection instead of delaying sleep
  (CrossPoint #3908 via CrossInk).
- Dictionary: a word that starts with an accented, Greek or Cyrillic capital (`Été`,
  `Être` at the start of a sentence) is now found under its lowercase headword
  (CrossPoint #4724).
- Dictionary: the first lookup in a large dictionary that ships without prepared index
  files no longer restarts the reader (task watchdog) while it indexes the dictionary.
- Clock: a BookOrbit or KOReader sync now also sets the reader's clock chip, so the time
  no longer jumps ahead again after a restart.
- Plugin catalog: a failed reinstall of a dictionary or other bundle logs the step that
  failed; the installed copy is still left untouched.

#### Installing over CrossPoint BookOrbit

CrossPoint BookOrbit 2.0.0.x compares as newer than 0.1.0-alpha.1 and looks for updates
in its own repository, so the first OrbitInk install is a USB or SD-card flash. Settings,
BookOrbit credentials, books, reading progress, annotations, bookmarks, statistics and
pending reading sessions stay where they are: OrbitInk reads the same folders and
identifiers. See [Installation](docs/installation.md).

### Metalio E-Ink 4 Plus (beta branch)

Work in progress on the `beta` branch only. These builds are not part of
0.1.0-alpha.1 and must not be flashed on a device yet.

#### Added

- A first firmware build for the Metalio E-Ink 4 Plus (ESP32-S31), compiled on its own
  toolchain (Arduino-ESP32 4.0 / ESP-IDF 6.1) so the EEGO A4 build is unchanged. It
  carries a Metalio E-Ink 4 Plus board profile and the device maker's EPDiy screen
  driver (black and white for now). It has not run on a device yet.
- The interface is sized for the 297 ppi screen. Menu and Home text is about a third
  larger, and the BookOrbit Home tiles get matching margins and spacing. Book images no
  longer come out cut and doubled on this larger screen. Checked in the simulator only.

#### Changed

- The Metalio E-Ink 4 Plus simulator now runs on the EEGO A4 simulator profile (touch
  with Home key, warm and cold frontlight, clock, battery gauge) instead of the X4 Pro
  profile, which main no longer has. The 1216x684 screen gallery renders all nine screens
  as before. Checked in the simulator only.
