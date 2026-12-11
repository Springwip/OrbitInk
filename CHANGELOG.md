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

#### Changed

- Check for Updates reads OrbitInk's public releases and installs only files named
  `orbitink-<device>*.bin`, so no firmware from another project can replace OrbitInk.
- Version numbers follow SemVer from `0.1.0-alpha.1`. Alpha, beta and release-candidate
  builds are published as pre-releases and are offered only when Include Release
  Candidates is on.
- The setup hotspot is named `OrbitInk`, the portal answers at `http://orbitink.local/`,
  and routers list the reader as `OrbitInk-<MAC>`.

#### Removed

- The read token compiled into update-capable builds: OrbitInk's releases are public.
- Firmware for the Xteink X3/X4 is no longer built or released, so an X3 or X4 stops
  receiving updates. The build configurations for the X4 Pro, X4 Classic, Seeed
  reTerminal Sticky and BOOX Picco are removed as well, and so is the code compiled only
  for the Picco, the Sticky, the X4 Classic and the X3. The X4 and X4 Pro code stays
  for now: the simulator's tests run on those two profiles. OrbitInk targets the EEGO
  Reader A4, with the Metalio E-Ink 4 Plus in preparation.
- Repository material OrbitInk does not use: the community funding and issue templates,
  the unpublished documentation website (`site/`), the Nix development shell, the
  font-release workflow that published to another project's storage, a duplicate copy
  of the Noto Sans Symbols 2 source font, and unreferenced documentation images. The
  user documentation now describes the EEGO A4 only.

#### Installing over CrossPoint BookOrbit

CrossPoint BookOrbit 2.0.0.x compares as newer than 0.1.0-alpha.1 and looks for updates
in its own repository, so the first OrbitInk install is a USB or SD-card flash. Settings,
BookOrbit credentials, books, reading progress, annotations, bookmarks, statistics and
pending reading sessions stay where they are: OrbitInk reads the same folders and
identifiers. See [Installation](docs/installation.md).
