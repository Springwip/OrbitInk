# Hardware capability contract

> [!NOTE]
> Proposal of 11 December 2026 from the former `docs/orbitink-vision-roadmap` branch (efdf9de).

Status: normative proposed product boundary; not an assertion that every feature is currently implemented or physically validated.

Legend: Shared = intended on both subject to regression/feasibility; Required exclusion = must not be included in that target; Target-only = intended for that board, not a promise of availability; Research = disabled until evidence/validation.

| Capability | EEGO Reader A4 | Metalio E-Ink 4 Plus | Rule |
| --- | --- | --- | --- |
| EPUB text, existing text formats, bookmarks/highlights | Shared | Shared | Common reading engine |
| Dictionary morphology, page history, jump back, series, reading profiles, publisher fonts | Shared | Shared | Verify memory and language coverage |
| BookOrbit text sync, stats, catalog, offline queue | Shared | Shared | No parallel stats authority |
| EPUB upload optimization, replacement continuity | Shared | Shared | Preserve identity and original where required |
| Original UI, FR/EN, dashboard, portal | Shared | Shared | Target-aware navigation and layout |
| Diagnostics, update, backup, recovery | Shared | Shared | Target-specific recovery and no cross-flash |
| VCOM/UC8279C A4 display path and calibration | Target-only | Required exclusion | Keep existing A4 improvements; no borrowed values |
| Metalio EPDiy/S31 panel driver, refresh/ghosting fixes | Required exclusion | Target-only / physical validation pending | No Metalio display library in A4 binary |
| Board-specific touch/input, RTC, battery gauge, USB, sleep | A4 implementation only | Metalio implementation only | Verify board-specific wiring, protocols and power state |
| Frontlight/warmth and scheduled light | Conditional: only lit A4 variants | Conditional: verify actual hardware support | Preserve existing A4 lighting and schedule behavior; hide controls when absent; verify each board |
| Native MP3/M4A/M4B audiobook playback and resume | Required exclusion | Research | No A4 parser/decoder/player for audio |
| EPUB 3 SMIL Media Overlay playback, synchronized highlights and page turns | Required exclusion | Research | A4 reads text without narration; no extraction/decoding audio |
| Local TTS, voice model loading, speech controls | Required exclusion | Research | No voice assets/dependencies/tasks in A4; no external TTS server |
| Speaker, audio codec, amplifier, volume controls | Required exclusion | Research | Verify physical routing and power |
| Bluetooth audio profiles, headphones, pairing for audio | Required exclusion | Research | Separate from non-audio Bluetooth/page-turners; do not disable unrelated supported functionality |
| USB-C DAC/audio host | Required exclusion | Research | Verify hardware, USB host, power, output formats |
| Audio control center/card, player screens, audio settings, audio-specific widgets | Required exclusion | Research | No A4 dead menus, strings, icons or portal controls |
| Audio playback in background, keep-awake, audio buffer/task | Required exclusion | Research | No A4 audio task, timer, queue, allocation or sleep changes |
| Native audiobook progress upload and audio-session accounting | Required exclusion | Research | A4 text sync may safely ignore unsupported server fields; do not fabricate conversions |
| Translation, manga/comic-specific features, Anki, games and general-purpose apps | Excluded globally | Excluded globally | Not part of roadmap |

The [existing A4 hardware guide](https://github.com/Springwip/OrbitInk/blob/28defb8f8e6dc8c9efcc177306eae5bc03dddcd2/docs/development/eego-a4-hardware.md) documents optional LM3630A frontlight probing, with lit/unlit variants. Existing frontlight support and its tests must be preserved. No new lighting capability may be assumed on an unlit device.

## Build contract

Current documented A4 targets: eego_a4, eego_a4-debug, eego-a4-simulator. Metalio targets: metalio_eink4plus and metalio-4plus-simulator. Recheck target names and variants before implementation.

All new capability flags default off for unsupported targets. Select source files, transitive libraries, generated assets, localization entries and task registration at build time; do not rely on runtime menu hiding, linker garbage collection alone, or unused stub services. Define the capability contract in one authoritative location consumed by the compiler, UI, portal and tests. Actual implementation names will be chosen after code audit.

## A4 mandatory negative checks (future CI gates)

- Build release, debug and simulator A4 configurations; inspect effective build flags, compilation units, dependency graph, linker map and binary symbols for audio implementation and dependencies. Maintain an audited deny-list of imported codecs, TTS engines/models, audio profiles/drivers, SMIL playback and audio-only generated assets. Verify no Metalio-only EPDiy/panel library.
- Assert absent audio menus, settings, shortcuts, dashboard widgets, portal controls and audio feature registrations in target UI and generated resources.
- Assert no audio task, buffer, timer, service or startup/keep-awake side effect.
- Test text reading of a supported EPUB containing Media Overlays; ignore unsupported audio gracefully and preserve progress/annotations.
- Compare flash, static RAM, peak heap/PSRAM, boot, page-turn latency, SD writes, sleep and battery behavior with pinned A4 baseline; document tolerances before implementation and reject unexplained regressions.
- Validate existing BookOrbit and text reading data after upgrade/rollback. Do not remove unrelated Bluetooth, EPUB image support, or general networking merely because an audio module also uses them.

## Metalio gates

Confirm exact board revision, factory firmware recovery and physical hardware before experimental flashing. Validate display/touch/RTC/frontlight/storage/sleep separately; then test each supported audio output, disconnection, pause/resume, seek, chapter boundary, malformed file, Media Overlay timing, memory/power/thermal budget, and reading continuity. Enable only validated capabilities. TTS language quality and resources and BookOrbit audio API are independent research gates.

Every candidate in the roadmap requires an explicit device classification before code is integrated. Unknown hardware-specific features remain excluded until evidence exists.
