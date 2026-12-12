<div align="center">

<img src="assets/branding/orbitink-banner.svg" alt="OrbitInk — Your reading. In sync." width="100%">

# OrbitInk · `beta`

**Physical validation of the prereleases, then the release-candidate audit**

Personal E-Ink firmware · EEGO Reader A4 · Metalio E-Ink 4 Plus

</div>

> [!WARNING]
> **This is the validation branch.** Builds from here are prereleases (`X.Y.Z-beta.N`, then `X.Y.Z-rc.N`), published
> on GitHub as pre-releases only: never "latest" and never on the Stable update channel. For the stable firmware, see
> the [`main` branch](https://github.com/Springwip/OrbitInk/tree/main).

## A personal project, shared as-is

> [!IMPORTANT]
> **OrbitInk is a strictly personal project, developed for my own reading needs. It is not a community firmware, a supported product or a project developed for other users.**

- No installation assistance, troubleshooting or individual technical support.
- No feature requests, support requests or requests to add devices.
- No commitment to review or respond to external issues, bug reports or pull requests.
- No promised release schedule, compatibility guarantee or obligation to continue development.

Anyone using a build from this branch is responsible for their installation, backups and recovery.

**Publicly available does not mean publicly maintained.**

## What this branch is for

OrbitInk keeps three permanent branches ([development cycle](docs/cycle-de-developpement.md), French):

| Branch | Role | Versions |
| --- | --- | --- |
| `develop/orbitink-next` | All development | `X.Y.Z-alpha.N` |
| `beta` (this branch) | Tests on the readers, then the release-candidate audit | `X.Y.Z-beta.N`, then `X.Y.Z-rc.N` |
| `main` | Stable firmware | `X.Y.Z` |

`develop/orbitink-next` is merged into `beta` (merge commits, never a rebase) once it passes the technical
validation: both firmwares build, the native, simulator and integration tests pass, and sizes and memory are
measured. While a beta is under test, `beta` takes no new features: a fix becomes a new `beta.N` and is ported back
to development. Passing tests are never a physical validation; only the maintainer validates a beta on the device,
moves it to release candidate and, after the full audit, into `main`.

## Current prerelease: 0.1.0-beta.1 (EEGO Reader A4)

The first beta. It brings the OrbitInk Next program (OrbitInk interface R3, diagnostics, advanced BookOrbit
features, battery and reading improvements, firmware management, flash savings) and the fixes from the first
tests of `0.1.0-alpha.1` on the A4: one status band and the same headings, rows, dialogs and buttons on every screen,
the original reader menu, Stable / Beta / Alpha / Manual update channels, the Library navigation bar, the Home sync
time, the reading streak, and the power journal.

- It is installed over the air from `0.1.0-alpha.1` (Settings > About > Updates, channel Alpha or Beta), or from the
  SD card. The previous firmware stays in the other slot (**Previous version**).
- Exact commit, SHA-256, changelog, known limits, test results, installation, recovery and the physical test protocol
  are in the prerelease's notes; the ELF and map files are kept for crash decoding.
- Known limits: the per-book statistics page keeps its older layout; long sub-page titles use the smaller interface
  font; catalog tiles and real covers in Recently added come with `beta.2`; the clock drift seen on the alpha is
  logged at boot but not yet fixed. Server certificates are not verified on the wolfSSL paths yet (next cycle).

## Interface

<img src="docs/orbitink-next/images/r3/gallery-a4-fr.png" alt="OrbitInk screens on the EEGO A4 simulator, French" width="100%">

<img src="docs/orbitink-next/images/r3/gallery-metalio-en.png" alt="OrbitInk screens on the Metalio E-Ink 4 Plus simulator, English" width="100%">

*Simulator captures (EEGO A4 and Metalio E-Ink 4 Plus profiles), not photographs of a device, taken shortly before
the beta.1 coherence pass. Books, text and figures are fictional.*

## Metalio E-Ink 4 Plus: where the port stands

The device is ordered and expected in early 2027. Until then, every result below is a software result, and no
Metalio prerelease is published.

| Area | State |
| --- | --- |
| Firmware build for the ESP32-S31 (Arduino-ESP32 4.0 / ESP-IDF 6.1, own PlatformIO env) | Implemented; built on every push |
| Board profile (pins, touch, frontlight, SD card, battery gauge, clock, motion sensor) | Implemented from the maker's sources; not validated on a device |
| Screen driver (maker's EPDiy port with the TPS65185 power chip) | Implemented, black and white only; not validated on a device |
| OrbitInk interface at 297 ppi | Validated on the simulator |
| Simulator profile at 1216 × 684 | Validated: renders every screen, passes the full smoke test |
| Per-panel VCOM calibration | Build-time setting only; the firmware cannot read the factory value yet |
| Grayscale images and anti-aliased text, power key wake, vibration, power off, USB Drive | Planned |
| Physical validation, power and performance measurements | Waiting for the device |

Details are in the [Metalio 4 Plus documentation](docs/metalio-4plus/README.md) (French), with the
[on-arrival checks](docs/metalio-4plus/controles-a-reception.md) that must pass before any daily use.

## Builds

| PlatformIO env | Purpose |
| --- | --- |
| `eego_a4` | EEGO Reader A4 firmware (prereleases are built with `CROSSINK_RELEASE_VERSION`) |
| `eego_a4-debug` | A4 build with performance traces and the diagnostics journal on |
| `metalio_eink4plus` | Metalio E-Ink 4 Plus firmware (ESP32-S31); **do not flash** before the on-arrival checks |
| `eego-a4-simulator`, `metalio-4plus-simulator` | Desktop simulators of both screens |

## Documentation

- [Changelog](CHANGELOG.md): `0.1.0-beta.1` at the top, then the OrbitInk Next line.
- [Development cycle](docs/cycle-de-developpement.md) and the [OrbitInk Next documents](docs/orbitink-next/)
  (French): lots, audit, flash savings, native tests, watch registry.
- [Metalio 4 Plus documentation](docs/metalio-4plus/README.md).
- [Documentation policy](docs/development/documentation-policy.md) and the [development guides](docs/development/README.md).

## Acknowledgements

OrbitInk would not exist without the work of the developers, contributors and communities behind these open-source
projects:

- [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) — the foundational e-reader firmware and reading experience.
- [CrossInk](https://github.com/uxjulia/CrossInk) — firmware enhancements, features and technical improvements.
- [CrossInk BookOrbit](https://github.com/agosez/CrossInk-Bookorbit) — the integration of BookOrbit into the e-reader experience.
- [BookOrbit](https://github.com/bookorbit/bookorbit) — the self-hosted reading ecosystem at the heart of my personal setup.
- [EPDiy](https://github.com/vroland/epdiy) and the Metalio E-Ink 4 Plus maker's port of it, which drive the 4 Plus screen.

OrbitInk is independent and is not an official release of, endorsed by, or affiliated with these projects. Their
teams are not responsible for OrbitInk or its support.

## Licensing

OrbitInk is distributed under the MIT license in [LICENSE](LICENSE). Original copyright notices, third-party
attributions and applicable license obligations are documented in [NOTICE.md](NOTICE.md). Components with their own
licenses remain subject to them; the EPDiy display library in `lib/EpdiyMetalio/` keeps its LGPL-3.0 license and is
described in [its README](lib/EpdiyMetalio/README.md).

---

<div align="center">

**ORBITINK**

*Your reading. In sync.*

</div>
