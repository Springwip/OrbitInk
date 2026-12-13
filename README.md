<p align="center">
  <img src="assets/branding/orbitink-banner.svg" alt="OrbitInk — Your reading. In sync." width="100%">
</p>

OrbitInk is a personal E-Ink firmware I use with my self-hosted [BookOrbit](https://github.com/bookorbit/bookorbit) library. The idea is simple: read on different devices, pick up where I left off, and keep my books, progress and reading history in sync.

I mainly work on the EEGO Reader A4. The Metalio E-Ink 4 Plus is also part of the project, but its firmware is still experimental.

## Features

- EPUB reading with customizable fonts and page layouts.
- Dictionary lookup, bookmarks, highlights and reading statistics.
- BookOrbit library browsing, downloads and synchronization.
- Offline reading and a customizable home screen.
- A local web portal for file transfers and home screen settings.

The reader interface is available in English and French.

## Screenshots

<table>
  <tr>
    <td align="center" width="33%"><img src="docs/images/screenshots/home.png" alt="Home"><br>Home</td>
    <td align="center" width="33%"><img src="docs/images/screenshots/reader.png" alt="Reader"><br>Reader</td>
    <td align="center" width="33%"><img src="docs/images/screenshots/stats.png" alt="Statistics"><br>Statistics</td>
  </tr>
</table>

*EEGO Reader A4 simulator, showing the interface on this branch.*

## Downloads

There are two branches: `main` for stable firmware and [`develop`](https://github.com/Springwip/OrbitInk/tree/develop) for ongoing work and test builds.

Firmware is available on the [Releases page](https://github.com/Springwip/OrbitInk/releases). There is no stable release yet. Make sure the firmware matches your device and back up your SD card before installing anything. The Metalio port has not been tested on physical hardware.

See the [user guide](docs/user-guide.md) for installation and recovery, or [getting started](docs/development/getting-started.md) to build from source.

## About this project

I develop OrbitInk for my own use and share it as-is. Feel free to use, modify or fork it, but I don't provide technical support, take feature or device requests, or commit to maintaining releases for others.

OrbitInk builds on the work of [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader), [CrossInk](https://github.com/uxjulia/CrossInk) and [CrossInk BookOrbit](https://github.com/agosez/CrossInk-Bookorbit), with [BookOrbit](https://github.com/bookorbit/bookorbit) at the heart of my reading setup. Many thanks to the people behind these projects.

OrbitInk is independent of those projects and is released under the [MIT license](LICENSE). Original credits and third-party licenses are in [NOTICE.md](NOTICE.md).
