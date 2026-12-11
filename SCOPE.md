# Project vision and scope

*Your reading. In sync.*

OrbitInk is a strictly personal, reading-first firmware maintained by Springwip. Public source and releases are shared as-is, without support or community commitments. The objective is a consistent, responsive reading experience across two selected readers connected to a self-hosted BookOrbit server.

## Devices and boundaries

- EEGO Reader A4 (ESP32-S3): primary, text-reading device. Preserve existing optimizations and stability.
- Metalio E-Ink 4 Plus (ESP32-S31): second device, experimental on beta until physical validation. Audio is a Metalio-only research and development area.
- No other hardware targets. Shared source does not imply feature parity. Each target has a separate binary and an explicit capability contract; see [hardware capability matrix](docs/development/hardware-capabilities.md).
- Native audio is explicitly forbidden in A4 builds: no player, TTS, Media Overlay playback, audio output, codecs, voice packs, audio UI or background audio services. Reading the text of a compatible EPUB with embedded narration remains desirable without processing its audio.

## Ecosystem

BookOrbit is the central connected service for library, progress, annotations, statistics, goals and dashboard. Preserve interoperability with KOReader and BookOrbit for iOS. Audio progress and cross-format continuity are research topics; never assume server endpoints or compatible identifiers exist. Offline text reading is fundamental. No separate TTS server is a dependency.

## Priorities

Stability and data integrity; reliable synchronization; accurate statistics; reading comfort; responsiveness; battery life; polished ergonomics; device-specific capabilities; maintainability. Do not compromise the A4 for features intended for Metalio.

## In scope

EPUB reading and existing supported text formats; library and series organization; dictionaries for known languages; typography and publisher fonts; bookmarks and highlights; reading navigation and history; reading profiles; local/remote library and offline queues; diagnostics, updates and recovery; coherent original interface in English and French; Metalio-only audiobook playback, EPUB 3 Media Overlays and optional on-device TTS subject to feasibility.

## Out of scope

Translation, manga/comic-specific features, OCR/panel segmentation, Anki and language-learning workflows, new Asian vertical-reading features, games, weather, RSS, AI assistants, calendars, task managers, general-purpose apps, and additional reader targets. Do not import these capabilities or their dependencies; existing inherited functionality is assessed separately before safe removal. Existing book-language support and user data must not be damaged.

## Engineering rules

Use the [architecture](ARCHITECTURE.md), [roadmap](ROADMAP.md), [repository organization](REPOSITORY-ORGANIZATION.md), [capability matrix](docs/development/hardware-capabilities.md) and [upstream register](docs/upstream/README.md) together. Select and adapt individual changes; preserve provenance and licensing. No mass merge of forks. A build or simulator test is not physical validation. Persisted data changes require tested migration and recovery. No stable release without explicit owner approval. Keep main, beta and develop/orbitink-next intact until normal validation and integration; temporary design/documentation branches are not permanent product lines.
