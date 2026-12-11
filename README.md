<div align="center">

<img src="assets/branding/orbitink-banner.svg" alt="OrbitInk — Your reading. In sync." width="100%">

# OrbitInk · `beta`

**Experimental integrations and the Metalio E-Ink 4 Plus port**

Personal E-Ink firmware · EEGO Reader A4 · Metalio E-Ink 4 Plus

</div>

> [!WARNING]
> **This is the experimental branch.** Nothing here is part of an OrbitInk release, and the Metalio E-Ink 4 Plus
> firmware has **never run on a device**. For the reference firmware and the validated feature set, see the
> [`main` branch](https://github.com/Springwip/OrbitInk/tree/main).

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

`beta` carries `main` (the EEGO Reader A4 firmware) plus work that is not ready for it:

- the port of OrbitInk to the **Metalio E-Ink 4 Plus** (ESP32-S31, 4.7" 1216 × 684 panel at 297 ppi);
- an interface that scales to that denser screen without changing the A4's;
- the build, simulator and documentation tooling for a device that is not yet in hand.

`main` is merged into `beta` regularly (merge commits, never a rebase), so the A4 firmware built from here matches
`main` apart from the version string. Work only reaches `main` after it has been validated on the device it
targets.

## Metalio E-Ink 4 Plus: where the port stands

The device is ordered and expected in early 2027. Until then, every result below is a software result.

| Area | State |
| --- | --- |
| Firmware build for the ESP32-S31 (Arduino-ESP32 4.0 / ESP-IDF 6.1, own PlatformIO env) | Implemented; built by CI on every push |
| Board profile (pins, touch, frontlight, SD card, battery gauge, clock, motion sensor) | Implemented from the maker's sources; not validated on a device |
| Screen driver (maker's EPDiy port with the TPS65185 power chip) | Implemented, black and white only; not validated on a device |
| Interface sized for 297 ppi (BookOrbit Home, themes, lists, menus, settings) | Validated on the simulator |
| Simulator profile at 1216 × 684 | Validated: builds, renders every screen, passes the full smoke test |
| Factory image layout (bootloader at `0x2000`, as the S31 requires) | Validated automatically by CI |
| Per-panel VCOM calibration | Build-time setting only; the firmware cannot read the factory value yet |
| Grayscale images and anti-aliased text, power key wake, vibration, power off, USB Drive | Planned |
| Physical validation, power and performance measurements | Waiting for the device |

None of it is integrated into `main` or published in a release. Details, component by component, are in the
[Metalio 4 Plus documentation](docs/metalio-4plus/README.md) (French).

## Interface on the 4 Plus

<table>
  <tr>
    <td align="center" width="25%"><img src="docs/images/metalio-4plus/home.png" alt="BookOrbit Home page at 1216 by 684 with the current book, streak, week, yearly goal, sync status and other books in progress"><br><em>BookOrbit Home</em></td>
    <td align="center" width="25%"><img src="docs/images/metalio-4plus/library.png" alt="Library page with Discover and Recently added shelves, catalog totals and the books on the card"><br><em>Library</em></td>
    <td align="center" width="25%"><img src="docs/images/metalio-4plus/stats.png" alt="Statistics page with a year of reading, finish date forecast, next badge, reading moments, weekdays and totals"><br><em>Reading statistics</em></td>
    <td align="center" width="25%"><img src="docs/images/metalio-4plus/reader.png" alt="An EPUB chapter opening in the reader, with the status bar"><br><em>EPUB reading</em></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/images/metalio-4plus/dictionary.png" alt="A word held on the page and its dictionary definition"><br><em>Dictionary lookup</em></td>
    <td align="center"><img src="docs/images/metalio-4plus/catalog.png" alt="The BookOrbit server catalog: continue reading, recently added, libraries, collections, authors, series and more"><br><em>BookOrbit remote catalog</em></td>
    <td align="center"><img src="docs/images/metalio-4plus/customize.png" alt="Editing the Home page on the reader: choosing among the dashboard layouts"><br><em>Dashboard customization</em></td>
    <td align="center"><img src="docs/images/metalio-4plus/settings.png" alt="Settings, Display tab"><br><em>Settings</em></td>
  </tr>
</table>

*Simulator captures, not photographs of a device. Each screen is drawn by this branch's own renderer on the
`metalio-4plus-simulator` profile (684 × 1216 in portrait), synced against a throwaway BookOrbit server. The books,
text, dictionary and reading figures are fictional. `scripts/metalio_readme_gallery.py` regenerates the set. The real
panel's grayscale, refresh and touch behaviour are not known yet.*

## Known limitations

- The screen driver, pin map and shared I²C bus have never been exercised on hardware. The maker documents three
  board revisions (1.2, 1.3, 1.4) with different pins; the profile follows 1.4.
- The display is black and white for now; grayscale images and anti-aliased text are not wired up.
- The panel's calibrated VCOM lives in the device's Bluetooth chip, not in flash. Until the firmware can read it,
  the driver uses the maker's generic 1200 mV unless a build sets `ORBITINK_METALIO_VCOM_MV`.
- USB Drive, power key wake, vibration and power off through the I/O expander are not implemented.
- Deep sleep uses a replacement for pin holding, which the S31 lacks; its power draw has never been measured.

The full list is in [known limitations](docs/metalio-4plus/limites-connues.md).

## Validation still to do

Before any daily use on the 4 Plus, the [on-arrival checks](docs/metalio-4plus/controles-a-reception.md) must pass,
in order: full flash backup and a tested restore, VCOM and board revision recorded, then display, touch, buttons,
SD card, frontlight, battery, sleep, Wi-Fi, BookOrbit sync and memory on the device. The
[test report](docs/metalio-4plus/rapport-de-tests.md) records what has been checked so far and how, and the
[roadmap](docs/metalio-4plus/feuille-de-route.md) the steps to a stable build.

## Builds

| PlatformIO env | Purpose |
| --- | --- |
| `eego_a4` | EEGO Reader A4 firmware, same as `main` |
| `metalio_eink4plus` | Metalio E-Ink 4 Plus firmware (ESP32-S31); **do not flash** before the on-arrival checks |
| `metalio-4plus-simulator` | Desktop simulator of the 4 Plus screen |
| `eego-a4-simulator` | Desktop simulator of the A4, the reference for comparing renders |

The **Beta build** workflow builds both firmwares and the screen gallery on every push to `beta`. Its artifacts are
`orbitink-<env>-beta-<commit>.bin`, plus a `.factory.bin` for a first install by cable. They are test builds, not
releases. Installing and restoring are covered in
[installation and recovery](docs/metalio-4plus/installation-restauration.md).

## Documentation

- [Metalio 4 Plus documentation](docs/metalio-4plus/README.md): hardware compatibility, installation and recovery,
  test report, limitations, on-arrival checks, roadmap.
- [Changelog](CHANGELOG.md): the beta-only changes are listed under *Metalio E-Ink 4 Plus (beta branch)*.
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
licenses remain subject to them; on this branch, the EPDiy display library in `lib/EpdiyMetalio/` keeps its LGPL-3.0
license and is described in [its README](lib/EpdiyMetalio/README.md).

---

<div align="center">

**ORBITINK**

*Your reading. In sync.*

</div>
