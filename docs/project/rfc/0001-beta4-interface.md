# RFC-0001 — Beta.4 reading-first interface

Date: 18 December 2026. Status: revised product direction accepted by the maintainer; implementation and device qualification open. Targets: A4 and Metalio (A4 physical feedback available; Metalio hardware pending). Related: P-01…P-09, [ADR-0002](../adr/0002-bookorbit-integration.md), [ADR-0003](../adr/0003-offline-first.md), [ADR-0004](../adr/0004-interface-contract.md), [ADR-0005](../adr/0005-interface-rendering.md).

## Problem and boundary

The R3 reference and the first beta.4 patches improve appearance but do not yet establish a complete reading journey. Books and reading must come first: choose a book, understand what it is about, start or resume it, switch books and continue on another reader through BookOrbit. Settings and technical tools support those tasks rather than competing with them.

The maintainer accepted this revision on 18 December 2026. It supersedes the earlier restriction to layout corrections and the earlier screen behaviour table (see [previous RFC revision](https://github.com/Springwip/OrbitInk/blob/b0c97c1889ff243c59a87cab52d0afec53bdc5c4/docs/project/rfc/0001-beta4-interface.md)). The bounded functional additions below belong to the last functional beta.4 package; beta.5 remains a quality-only cycle. No full-text search inside books, grayscale interface redesign, audio, new sync service or broad architecture rewrite is approved. Preserve all existing capabilities, data and target-specific behaviour. If an addition cannot be made safe in this cycle, document the evidence and obtain the maintainer's explicit deferral; do not move it silently into beta.5.

The audit base is [develop b0c97c1889ff](https://github.com/Springwip/OrbitInk/tree/b0c97c1889ff243c59a87cab52d0afec53bdc5c4), with the earlier patch report and first A4 photographs as separate evidence. Local unpublished patches were not available for source inspection. The intended behaviour below is not a claim that the implementation is complete.

## Evidence and reuse

| Finding | Existing implementation and required delta |
| --- | --- |
| Local library | [LibraryActivity](https://github.com/Springwip/OrbitInk/blob/b0c97c1889ff243c59a87cab52d0afec53bdc5c4/src/activities/library/LibraryActivity.cpp#L730-L1130) already has search (title, author, series), sorting, All / Books / Series, status and return state. Activation opens the reader directly. Introduce a shared detail route and explicit quick resume. Distinguishing unread from in-progress requires a real status extension. |
| Synopsis | [BookOrbit detail request](https://github.com/Springwip/OrbitInk/blob/b0c97c1889ff243c59a87cab52d0afec53bdc5c4/src/network/BookOrbitCatalogClient.cpp#L574-L611) omits description; [local metadata](https://github.com/Springwip/OrbitInk/blob/b0c97c1889ff243c59a87cab52d0afec53bdc5c4/lib/Epub/Epub/BookMetadataCache.h#L17-L26) likewise lacks it. The [BookOrbit API](https://github.com/bookorbit/bookorbit/blob/652e5ce6fe61c4b9c656e12352c625453b490596/server/src/modules/koreader/koreader-catalog.service.ts#L1273-L1288) supplies description. Confirm the deployed server contract and extract EPUB OPF description for local files. |
| Reading continuity | [RecentBooksStore](https://github.com/Springwip/OrbitInk/blob/b0c97c1889ff243c59a87cab52d0afec53bdc5c4/src/RecentBooksStore.h) and [BookOrbitHomeStore](https://github.com/Springwip/OrbitInk/blob/b0c97c1889ff243c59a87cab52d0afec53bdc5c4/src/BookOrbitHomeStore.h#L38-L69) are distinct sources. Recent is not synonymous with in-progress. Merge confirmed identities in a presentation view; do not create another writable reading store. |
| Downloads and series | [Catalog browser](https://github.com/Springwip/OrbitInk/blob/b0c97c1889ff243c59a87cab52d0afec53bdc5c4/src/activities/browser/bookorbit/BookOrbitCatalogBrowserActivity.cpp#L1333-L1381) has prepared, validated downloads and matching. [End of book](https://github.com/Springwip/OrbitInk/blob/b0c97c1889ff243c59a87cab52d0afec53bdc5c4/src/activities/reader/EndOfBookOptions.cpp#L45-L53) already suggests the next volume. Reuse both; distinguish downloading from opening. |
| Navigation | [ActivityManager](https://github.com/Springwip/OrbitInk/blob/b0c97c1889ff243c59a87cab52d0afec53bdc5c4/src/activities/ActivityManager.cpp#L1188-L1218) frees the stack for TLS memory. Restore a lightweight origin after network execution, not a large retained UI stack. |
| Menus | [SettingsR3](https://github.com/Springwip/OrbitInk/blob/b0c97c1889ff243c59a87cab52d0afec53bdc5c4/src/activities/settings/SettingsR3.cpp#L23-L135), [reader drawer](https://github.com/Springwip/OrbitInk/blob/b0c97c1889ff243c59a87cab52d0afec53bdc5c4/src/activities/reader/EpubReaderDrawerR3.cpp#L33-L95) and [reader menu model](https://github.com/Springwip/OrbitInk/blob/b0c97c1889ff243c59a87cab52d0afec53bdc5c4/src/activities/reader/EpubReaderMenuModel.h#L192-L263) contain existing functions that must all be mapped to the revised menu, including alternate physical input. |

## Navigation contract

The permanent destinations remain Home / Books / BookOrbit / Settings (Accueil / Livres / BookOrbit / Réglages). Secondary destinations retain their domain and origin; Back restores list, filter, series, selection, focus and scroll position. Full-screen reading, keyboard, editing and confirmations are contextual and do not show the main navigation bar. The old configurable Books/Files exchange remains available; Files is an auxiliary entry by default.

| Surface | Required presentation and routes |
| --- | --- |
| Home | Main current local book with cover, author, title, progress, Resume and separate detail action. Two other in-progress books when available, direct resume and View all → In progress. Reading statistics, discreet sync state, customization, Files, Transfers and global annotations in secondary routes. Preserve customizable Home pages; dots only when there is more than one page. |
| In progress | Combined local and cached BookOrbit in-progress books, recent reading order, All / On this reader. Local books resume directly; remote-only entries show availability and download action. Exclude confirmed finished books, not arbitrary 100% positions. Book rows link to detail. Cache age visible; no connection required to switch to another local book. |
| Library | All groups series and standalone books, Books lists individual local books, Series lists series. Local search stays visible, with status All / To read / In progress / Finished; unknown state is not silently classified. Sort and grid/list. A cover or row opens detail. Preserve explicit quick reading action where appropriate, files, import, reindex and existing Library preferences. |
| Series | Ordered volumes, progress, completion and local/remote availability when identity confirmed. Retain bottom navigation in standard Library route, restore origin on Back. Continue the appropriate volume, including missing-volume guidance; never skip an absent tome or merge homonymous series on name alone. |
| Book detail | One presentation contract for Home, local library and remote catalogue. Cover, author, title, series/volume link, format/availability, progress where known, primary action, synopsis excerpt and full synopsis if truncated, meaningful stats and related volumes when available. Local book: Read / Resume / Reread; remote-only: Download and read, plus Download without opening. No reset on Reread without explicit request. |
| BookOrbit | Compact sync health and Sync action, then remote search, catalogue shortcuts All books / In progress / To read / Categories, and recent additions not downloaded. Categories preserve authors, series, libraries, collections and Smart Scopes supported by the server. Empty, unconfigured, unavailable, failed and cached states are distinct. History, sync control, account and catalog refresh remain reachable via the secondary menu. Cloud/sync tab icon; catalog bag icon. Back from catalog restores BookOrbit. |
| Statistics | Direct Week / Month / Year selection, hardware input, local lifetime totals explicitly labelled as on this reader. Do not invent yearly finished-book counts. Display period/source, denominator and meaningful empty states. |
| Reader | Full-screen reading; menu described below, with direct Switch book and Exit. Keep every applicable tool, per-book settings and existing quick actions. |
| Settings | Four reading categories, four connection categories, six system categories; scroll naturally rather than compressing controls. See hierarchy below. |

Target interaction budget: resume the latest or another visible local book in one action from Home; select a new book in Library and read from its detail in two actions once the item is visible; switch from a reading page through menu → Switch book → selected local book in three actions. Download and read is a single explicit action from remote detail, followed by progress/cancellation and error handling. Text search inside the book remains deferred, unlike existing Library search.

## Settings hierarchy

One canonical destination per function, with contextual shortcuts to the same implementation. Make entries conditional on real capabilities, not on artwork. Retain settings keys, current defaults, scope and persisted values. Reconcile every inherited setting against this map before writing or removing a view.

| Group / category | Submenus and tools |
| --- | --- |
| Reading experience / Reading | Text (font, size, spacing, smoothing, darkness, real supported TTF weight and advanced raster settings, reading aids), Page (margins, alignment, hyphenation, paragraphs, CSS/images, orientation), Dictionaries and Reading information (reader bars and indicators). |
| Reading experience / Display | Screen and refresh, sleep/startup presentation and cover/image options, supported frontlight and schedule, Home customization shortcut. A4 VCOM belongs to Diagnostics. |
| Reading experience / Controls | Physical buttons, touch zones, gestures and supported sensor actions, mappings, orientation, quick actions, touch lock. |
| Reading experience / Reading statistics | Tracking, inactivity/session settings, backups/reset, lifetime figures and shortcut to statistics view. |
| Connections / Wi-Fi | Saved networks, connection, advanced power/transmission settings. |
| Connections / BookOrbit | Account/server/authentication, download directory, sync policy and triggers, cached Home lists, sync history/control shortcuts. |
| Connections / Transfers | Wi-Fi portal, Calibre Wireless, hotspot, USB where supported, OPDS browsing, nearby books and compatible position/statistics transfer. |
| Connections / Services and extensions | KOReader sync configuration and supported compatible server features, OPDS servers and download directory, extension management. |
| System / Language and time | EN/FR, keyboards, fallback fonts, time/date format, zone and clock sync or manual setting, supported sleep clock. |
| System / Device | Name, sleep timeout, supported hardware/system settings; no duplicated Wi-Fi power setting. |
| System / Storage | Files, directories, visibility, settings backup/restore, derived cache cleanup and orphan cleanup; shortcut to statistics backup. Durable data is not cache. |
| System / Update | Version, channel, check/update from SD, release notes, verified rollback. |
| System / Diagnostics | Memory, flash/OTA, SD, battery, restart, server and sync diagnostics, logs/export, benchmark, supported calibration/VCOM and recovery procedures. |
| System / About | Build and device information, credits, licences, update shortcut. |

Library view controls remain in Library. Its secondary menu retains existing preferences (metadata, list/recents mode, completed books, grouping, genre, file formats, folder organization), reindex, Files and Transfers. Files retains folder/file selection, move/rename/delete, favourites, wallpaper folders, visibility and existing sharing actions; available from Library, Home and Storage. No unexplained Other settings entry.

## Reading menu and local/remote actions

The reading menu is a compact bottom sheet over the page with title, chapter and progression, supported synchronization and frontlight shortcuts, more actions and Close (distinct from quitting). Main actions:
- Contents; Text; Bookmarks; Annotations (existing highlights/notes only); Dictionary; Go to…
- Switch book opens In progress, prioritizing local titles; Exit book is separate.
- Bookmarks and Annotations have meaningful empty states and applicable creation/management actions. Dictionary opens selection or installation guidance if unavailable.
- More actions are grouped: Reading (refresh, orientation, timer, auto-turn, advanced text/page), This book (detail, per-book settings, dictionary, statistics, completion, maintenance), Sync and sharing (configured providers, Nearby, supported capture/QR), Controls. Keep existing formats' real capabilities and do not promise EPUB-only tools in TXT/Markdown.
- Text darkness is only active with grayscale text smoothing; otherwise explain the prerequisite. True weight is separate for supported TTF fonts; lateral margins explicitly labelled, vertical margins accessible, justification off = left alignment in supported locales. Distinguish per-book settings from global defaults; never overwrite either silently.
- Book detail more menu groups existing actions by purpose: reading/completion, statistics, sync, share, per-book settings, remove from recents and file/cache management. Destructive operations confirm the exact scope; removing a local copy is not deleting remote data.

## Data and continuity

Follow the [architecture dossier](../ARCHITECTURE.md#reading-first-presentation-extension-beta4-target), existing sync contracts and storage safeguards. BookOrbit is the source of remote data; local durable state remains essential.

- Fetch bounded synopsis on detail demand from verified remote API (description) or EPUB OPF metadata (dc:description), with safe text conversion and cache. Do not parse the entire collection at Library startup or store all descriptions in RAM. Never confuse missing description with unavailable remote data. Preserve international characters.
- Match local copies to confirmed server/account/book/file identities and existing download index/matching logic. Do not join by title, merge different editions, invent series identity or infer completion from percentage alone. Preserve distinct unknown states and label source/age.
- Before opening another book, persist the old position and queued events, finalize a session once, release the previous reader, then open the next. Recover from save failure with Retry/Cancel. Never require network before reading a local book. Use existing intelligent/ask sync policy rather than choosing the largest percentage.
- Reuse staged validated EPUB download, cancellation, SD capacity checks and association/index update. Preserve previous valid file on failure. Download without opening returns to detail in local state; Download and read opens after validation with position according to existing sync policy; network failure after a valid download must not block local reading.
- Use verified server/catalog capabilities and pagination, local-first views and cache age. No network call during paint. Distinguish account configured, server reachable, queue pending and operation acknowledged. Do not report completion of all sync work from one acknowledgement.

## Native visual specification

Retain the editorial hierarchy: Inter, ChareInk7 title direction, strong monochrome contrast and restrained separators. The approved 1-bit trial in ADR-0005 must be qualified; do not change the reading engine. Prioritize larger meaningful covers, compact heading/filter bands, clear action/selection states, no faux bold or ornamental gray. Keep long labels and title wraps clear of controls. A4 552 × 768; Metalio 684 × 1216 uses its own safe geometry, not a stretched A4 mockup. Preserve safe bottom and corner margins; scroll before shrinking controls. Aim for touch bands around 7–8 mm where feasible, with icon hit targets larger than bitmap. Qualify real buttons/focus and supported hardware.

## First device feedback and acceptance

These findings were observed on photographs/reported by the owner during the first A4 test. They are not assumed to reproduce on Metalio. The exact local test build must be recorded before a before/after comparison.

| ID | Finding | Acceptance |
| --- | --- | --- |
| B4-UI-01 | Home cover small; excessive blank between resume action and reading stats; other readings compressed | Increase cover or rebalance within safe bounds, preserve readable buttons, customizable pages and useful spacing; do not cause overlap with navigation |
| B4-UI-02 | A reading at 100% coexists with a lifetime count of zero | Inspect local completion flag, fixture/history and statistics source. Define truthful display; do not overwrite user completion data or assume all 100% positions are completed |
| B4-UI-03 | Ambiguous reading streak label | Prefer an unambiguous FR/EN label for consecutive reading days, fit within metric cell and distinguish it from book series |
| B4-UI-04 | Library heading/controls consume too much height; covers small; last progress track/percentage approaches lower bar | Compact header and enlarge covers where space permits, reserve safe bottom margin and verify every row/grid at native dimensions. Maintain touch hit rectangles, focus and list/series modes |
| B4-UI-05 | BookOrbit has a large blank region and recent additions are absent | Distinguish unconfigured, offline, cache absent, no eligible recent additions and stale cache; show actionable honest state. Adapt spacing to actual content, keep history and catalog accessible; avoid pointless requests during paint |
| B4-UI-06 | Settings rows dense | Permit natural scrolling rather than shrinking fonts or targets to fit 14 rows; verify all categories and back paths on A4 and Metalio |
| B4-UI-07 | Physical safe area, alignment and reading comfort | Check rounded panel corners, bottom bar, separators, inverse text, accent coverage and focus. Measure native geometry, then confirm on the actual A4 |

Additional checks: date as well as time for old cached data, explicit denominator for reading averages, dictionary install path if no dictionaries exist, behaviour when font or smoothing changes. Use real fixture data; do not delete test-looking books or data to make the screen look cleaner.


## Alternatives and consequences

Reject a visually attractive but functionally incomplete redesign, an all-network library and a separate writable presentation database. Reuse existing activity, Library, download and sync services; extend only the missing presentation/data contracts. Added synopsis caching and remote/local aggregation consume SD/heap and may introduce identity/migration risks; bound and measure them. A physical A4 test must demonstrate improved usability and no regression before the freeze. Metalio remains independently qualified, first via its native simulator. The prior [R3 specifications](../../interface-concept/README.md) remain useful for unaffected elements; revised affected screen contracts are subordinate to this RFC.

## Verification and delivery

- B4-01: reconcile published code, local patches, actual A4 build and all previous arbitrages. Build a route/action/return/availability matrix and record any unexplained discrepancy before adapting code.
- Exercise the full local and remote reading journeys: search, summary, missing summary, long/Unicode metadata, cached/offline detail, series with missing or distant volumes, same title/different edition, switch A→B→C→A and position/session durability.
- Test interrupted download, full/corrupt SD, cancellation, already-downloaded item, idempotent retries, sync conflict and unavailable server; verify confirmed vs pending state, return origin and no forced network on local resume.
- Validate all inherited settings/actions, format-specific menus and per-book/global scope, EN/FR focus/touch, missing cover/account/cache, large library, scrolling, inverse glyphs and both native panel sizes. No test weakened; no user data deleted for visual convenience.
- Build both targets and run native, simulator and BookOrbit integration suites. Compare heap/PSRAM, largest free block, flash/OTA reserve, navigation/reading latency, SD/network activity and affected refresh/power using matched fixtures. Label unavailable measurements. Record exact captures and build IDs; repeat actual A4 tests in day/frontlight. Qualify Metalio physically when available.
- Update existing affected editable screen specifications and evidence, marking older R3 layouts superseded where they conflict; no separate roadmap or invented screenshots. Confirm full route coverage and user-data compatibility. The maintainer accepts actual A4 results and dispositions; no release, main merge or new branch authorised by this RFC.

Engineering sequence and gates: [implementation plan](../IMPLEMENTATION.md). Beta.5 is frozen against the accepted and measured beta.4, not against a mockup.
