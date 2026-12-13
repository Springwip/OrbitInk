# Upstream monitoring and selective integration

> [!NOTE]
> Initial register of 11 December 2026 from the former `docs/orbitink-vision-roadmap` branch (efdf9de).
> The live record of what was watched, kept or rejected is the [watch registry](../orbitink-next/registre-veille.md).

Maintain a register, not automatic fork merges. All candidates require an exact commit/file inventory, existing-equivalent audit, license review, dependencies, target classification, resource impact, acceptance tests and status before implementation. Initial inventory below is based on upstream README documentation, not a code audit.

| Project | Monitoring scope |
| --- | --- |
| [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) | Reader fixes and general improvements |
| [FreeInk SDK](https://github.com/Free-Ink/freeink-sdk) | Target drivers, hardware and SDK |
| [CrossInk](https://github.com/uxjulia/CrossInk) | Performance and relevant reading improvements |
| [CrossInk BookOrbit](https://github.com/agosez/CrossInk-Bookorbit) | BookOrbit integration |
| [BookOrbit](https://github.com/bookorbit/bookorbit) | Actual server APIs, identity, sync semantics |
| [EchoPoint](https://github.com/hva-org/echopoint) | Metalio-only audio, narration, display fixes |
| [Matcha Reader](https://github.com/eszter007/matcha-reader) | Shared text-reading improvements |
| [DoceInk](https://github.com/Faga250885/Doceink) | Passive inspiration only; firmware source not found in public root; no integration commitment |

## Initial candidate register

| Candidate | Origin | A4 | Metalio | Decision / condition |
| --- | --- | --- | --- | --- |
| Dictionary word-form lookup (including French conjugations) | Matcha | Candidate | Candidate | Audit existing dictionaries; test relevant languages |
| Jump Back, Recent Pages | Matcha | Candidate | Candidate | Preserve positions over sleep/restart |
| Series stacks and sorted volumes | Matcha | Candidate | Candidate | Use BookOrbit metadata where appropriate |
| Publisher TTF/OTF fonts | Matcha | Conditional | Conditional | PSRAM, license and rendering tests |
| EPUB optimization on upload | Matcha | Conditional | Conditional | Preserve identity, annotations, formatting and recover original |
| Position preservation after file replacement | Matcha | Candidate | Candidate | Test editions/changed chapters; no filename-only unsafe matching |
| End-of-book summary and per-book insights | Matcha | Candidate | Candidate | BookOrbit-backed; no duplicate stats engine |
| Transparent sleep screen, vocabulary history | Matcha | Deferred | Deferred | Low priority; no learning workflow |
| Frontlight scheduling | Matcha | Conditional (lit variants) | Conditional | Audit existing schedule implementation/tests before considering any import; only when hardware supports it |
| Translation, language learning, Anki, Asian vertical-layout additions, manga/CBZ panel/OCR | Matcha | Exclude | Exclude | Out of scope |
| MP3/M4A/M4B playback, speed, chapter seek, position | EchoPoint | Exclude | Research | Validate codec dependencies and outputs |
| EPUB Media Overlay narration, highlighting and page following | EchoPoint | Exclude | Research | Verify BookOrbit Read Aloud format interoperability |
| Local TTS | EchoPoint | Exclude | Research | Documented voices EN/VI only; evaluate required language support and memory |
| Bluetooth audio, speaker, USB-C DAC, control center | EchoPoint | Exclude | Research | Board and SDK validation; separate non-audio Bluetooth |
| EPDiy/S31 panel fixes, refresh and sleep | EchoPoint | Exclude | Candidate | Compare current Metalio SDK and upstream patches; physical validation |
| Games | EchoPoint | Exclude | Exclude | Out of scope |
| Audio sync with BookOrbit | OrbitInk-specific | Exclude | Research | Not claimed available upstream; confirm APIs and semantics |

## Provenance and licensing

Initial documentation snapshots: EchoPoint README blob aa857a76eb8ded6380a46aa4d1083c6b6e7f91ff; Matcha README (resolve exact commit during differential audit). Both projects describe MIT-covered original code and GPLv3 combined firmware because of wolfSSL. Verify each imported file, transitive library, model, font and generated resource, and the distribution obligations of OrbitInk's combined binary. Do not assume repository-level MIT grants rights to all dependencies. Preserve copyright and notices; document source availability where required.

For every accepted item record: candidate ID, upstream repository and commit SHA, original paths/license, local implementation paths, target matrix, existing equivalents, dependency/resource analysis, test evidence, decision and integration commit. Unknown status is not a reason to enable a feature. Reject irrelevant imports even when technically portable.
