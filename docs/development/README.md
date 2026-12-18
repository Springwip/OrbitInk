---
title: Development
nav_order: 2
has_children: true
---

# Development

Start with [Getting started](getting-started.md) to build OrbitInk locally. [Architecture](../project/ARCHITECTURE.md) explains how the code fits together, and [Testing and debugging](testing-debugging.md) is useful when something breaks.

## Reference

- [Project handbook](../project/README.md) — product contracts, architecture dossier, work packages, RFCs and decisions.
- [Icons](icons.md) and [fonts](font-development.md)
- [Dictionaries](../dictionary-development.md) and [plugins](plugin-development.md)
- [File formats](../file-formats.md), [safe writes on the SD card](safe-writes.md) and [web server endpoints](../webserver-endpoints.md)
- [EEGO A4 hardware](eego-a4-hardware.md)
- [Documentation policy](documentation-policy.md)

## Releases

Check the compile workflow and its asset preparation before publishing a draft. If preparation fails, retry with the same release tag and exact source commit; never move a published tag to another build.

The [previous release asset procedure](https://github.com/Springwip/OrbitInk/blob/0ff18b60c19b5d8dc694f5247e804cfeb3e85d1d/docs/development/README.md) describes the inherited language and hyphenation publishing workflow in detail. Check the current workflow before using those instructions.

See also the [development cycle](../cycle-de-developpement.md) for the current two-branch release process.
