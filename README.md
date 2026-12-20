<p align="center">
  <img src="assets/branding/orbitink-banner.svg" alt="OrbitInk — Your reading. In sync." width="100%">
</p>

This is where I work on the next version of OrbitInk, my personal E-Ink firmware built around [BookOrbit](https://github.com/bookorbit/bookorbit).

I want reading to feel the same whether I'm on my EEGO Reader A4 or another device connected to my library. That means keeping progress and annotations in sync, making books easy to find, and keeping the reader fast and simple.

## What's new

The current development version brings a new interface, a bilingual web portal, better BookOrbit integration, reading statistics and diagnostics. Firmware updates now include settings backups and a way to return to the previous version.

I've also made room for future improvements by removing unused features and reducing the size of the firmware, without changing the partition layout.

- **EEGO Reader A4:** `2.1.0-beta.4`, published on 20 December 2026, is the current test build. It brings the new interface, book details, a new Library, and finished, abandoned and ratings shared with BookOrbit.
- **Metalio E-Ink 4 Plus:** experimental; physical testing still to come.

Beta.4 was the last beta with new features. Beta.5 is about measurement, targeted fixes, more reliable tests and the first steps to simplify the code, with no new features. Betas 6 and 7 continue that work on the reader and the startup code, and beta.8 is kept for the rendering core if it is needed. The release candidate and the stable `2.1.0` come only after that, once quality, performance and reliability are proven. See the [project plan](docs/project/IMPLEMENTATION.md) and [changelog](CHANGELOG.md).

## Screenshots

<table>
  <tr>
    <td align="center" width="33%"><img src="docs/images/screenshots/home.png" alt="Home"><br>Home</td>
    <td align="center" width="33%"><img src="docs/images/screenshots/library.png" alt="Library"><br>Library</td>
    <td align="center" width="33%"><img src="docs/images/screenshots/book.png" alt="Book details"><br>Book details</td>
  </tr>
  <tr>
    <td align="center" width="33%"><img src="docs/images/screenshots/reader.png" alt="Reader"><br>Reader</td>
    <td align="center" width="33%"><img src="docs/images/screenshots/reader_menu.png" alt="Reading menu"><br>Reading menu</td>
    <td align="center" width="33%"><img src="docs/images/screenshots/catalog.png" alt="BookOrbit"><br>BookOrbit</td>
  </tr>
</table>

*`2.1.0-beta.4` interface, captured in the EEGO Reader A4 simulator with invented books. Not a physical-device test.*

[Statistics](docs/images/screenshots/stats.png) · [Settings](docs/images/screenshots/settings.png) · [Dictionary](docs/images/screenshots/dictionary.png) · [Web portal](docs/images/screenshots/portal.png)

## Testing and releases

Beta, release candidate and stable builds all come from `develop`. A stable release is the code of a release candidate that has passed physical testing and final validation.

Test builds are available on the [Releases page](https://github.com/Springwip/OrbitInk/releases) and through the **Beta** update channel. They may contain bugs. Back up your SD card first.

Since beta.3, network connections verify the server certificate (see the [changelog](CHANGELOG.md)); beta.2 and earlier did not, so avoid them on untrusted networks. Do not flash the experimental Metalio firmware before hardware validation.

## Project notes

[User guide](docs/user-guide.md) · [Build instructions](docs/development/getting-started.md) · [Design reference](docs/interface-concept/README.md) · [Development cycle](docs/cycle-de-developpement.md)

The [project handbook](docs/project/README.md) is the single entry point for product requirements, architecture, decisions, implementation and previous evidence. Earlier development notes remain [in the Git history](https://github.com/Springwip/OrbitInk/blob/a6eb251ad344635b12055890c92cb3fec3f1ad46/README.md).

This is a personal project, shared as-is without support or a release schedule. It builds on [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader), [CrossInk](https://github.com/uxjulia/CrossInk), [CrossInk BookOrbit](https://github.com/agosez/CrossInk-Bookorbit) and [BookOrbit](https://github.com/bookorbit/bookorbit).

[MIT license](LICENSE) · [Credits and third-party licenses](NOTICE.md)
