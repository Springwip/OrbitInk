<p align="center">
  <img src="assets/branding/orbitink-banner.svg" alt="OrbitInk — Your reading. In sync." width="100%">
</p>

This is where I work on the next version of OrbitInk, my personal E-Ink firmware built around [BookOrbit](https://github.com/bookorbit/bookorbit).

I want reading to feel the same whether I'm on my EEGO Reader A4 or another device connected to my library. That means keeping progress and annotations in sync, making books easy to find, and keeping the reader fast and simple.

## What's new

The current development version brings a new interface, a bilingual web portal, better BookOrbit integration, reading statistics and diagnostics. Firmware updates now include settings backups and a way to return to the previous version.

I've also made room for future improvements by removing unused features and reducing the size of the firmware, without changing the partition layout.

- **EEGO Reader A4:** `0.1.0-beta.2` is the published test build; the beta.4 interface is undergoing device testing separately.
- **Metalio E-Ink 4 Plus:** experimental; physical testing still to come.

The next beta is focused on choosing and resuming books: consistent menus, book details and synopsis, several current reads and a more useful BookOrbit catalogue. These are the approved beta.4 targets, not published features. The following beta is reserved for audit, optimisation and hardening. See the [project plan](docs/project/IMPLEMENTATION.md) and [changelog](CHANGELOG.md).

## Screenshots

<img src="docs/interface-concept/evidence/r3/gallery-a4-en.png" alt="OrbitInk interface on the EEGO Reader A4 simulator" width="100%">

*R3 interface baseline, captured in the simulator before the beta.4 redesign. Not a physical-device test.*

[French interface](docs/interface-concept/evidence/r3/gallery-a4-fr.png) · [Metalio](docs/interface-concept/evidence/r3/gallery-metalio-en.png) · [Web portal](docs/interface-concept/evidence/r3/14-portal-i18n-desktop.png)

## Testing and releases

Alpha, beta and release candidate builds come from `develop`. Once a version has passed physical testing and final validation, it moves to [`main`](https://github.com/Springwip/OrbitInk/tree/main) for a stable release.

Test builds are available on the [Releases page](https://github.com/Springwip/OrbitInk/releases) and through the **Beta** or **Alpha** update channel. They may contain bugs. Back up your SD card first.

The published beta.2 still has network features without server certificate verification; avoid using them on untrusted networks. The development changelog records the TLS verification changes for beta.3, which must be qualified before release. Do not flash the experimental Metalio firmware before hardware validation.

## Project notes

[User guide](docs/user-guide.md) · [Build instructions](docs/development/getting-started.md) · [Design reference](docs/interface-concept/README.md) · [Development cycle](docs/cycle-de-developpement.md)

The [project handbook](docs/project/README.md) is the single entry point for product requirements, architecture, decisions, implementation and previous evidence. Earlier development notes remain [in the Git history](https://github.com/Springwip/OrbitInk/blob/a6eb251ad344635b12055890c92cb3fec3f1ad46/README.md).

This is a personal project, shared as-is without support or a release schedule. It builds on [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader), [CrossInk](https://github.com/uxjulia/CrossInk), [CrossInk BookOrbit](https://github.com/agosez/CrossInk-Bookorbit) and [BookOrbit](https://github.com/bookorbit/bookorbit).

[MIT license](LICENSE) · [Credits and third-party licenses](NOTICE.md)
