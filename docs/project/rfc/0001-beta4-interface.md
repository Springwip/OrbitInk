# RFC-0001 — Beta.4 interface completion

Date: 18 December 2026. Status: direction and prior arbitrages accepted; implementation and device qualification open. Targets: both readers (A4 physical feedback available; Metalio simulator only for now). Related: P-03…P-09, [ADR-0004](../adr/0004-interface-contract.md), [ADR-0005](../adr/0005-interface-rendering.md).

## Problem and boundary

The R3 design reference and the newer book-first proposal are not identical. Isolated mockups missed existing routes and device constraints; first on-device testing found spacing and data-state issues. The objective is to finish the current interface, not to redesign it again or add functionality. The initial A4 test and the local patch report are evidence of work and observations, not proof that the exact patches are on `develop` or that the candidate passed all physical tests.

Preserve the existing firmware capabilities, official identity, EN/FR strings, other established settings and user data. The R3 [specifications and geometry](../../interface-concept/README.md) remain the reference for unaffected elements. This RFC records the accepted changes; regenerate affected reference specifications after qualification and retain their historical provenance.

## Accepted behaviour

| Surface | Contract |
| --- | --- |
| Home | Book-first presentation, resume current book, reading summaries and other reading routes. Page dots only if at least two configurable pages exist |
| Library | All / Books / Series, local search (already exists in `LibraryActivity::openSearch()`), independent status filter, grid/list and meaningful sorting. Series detail retains lower navigation in standard Library navigation; Back restores the previous view |
| Statistics | Direct Week / Month / Year selection, supported physical input, lifetime totals identified as local to this reader. Do not claim yearly completed-book count where unavailable |
| BookOrbit | Connection and sync state; history explicitly called synchronization history; recent server additions absent from card, identified as cached when applicable; cloud/sync tab icon and catalog bag icon; catalog Back goes to BookOrbit |
| Reader menu | Contents / Text / Bookmark / Dictionary / Notes / Exit; retained existing actions in complementary menu. Notes opens its empty state if necessary. Dictionary offers selection or installation guidance when unavailable |
| Text | Label text darkness accurately; expose its controls only when the relevant grayscale smoothing path is active. Actual weight is separate when supported by the font. Label horizontal margins explicitly; other margins remain reachable; justification off means left aligned in the supported locales |
| Settings | Reading experience: Reading, Display, Navigation, Reading statistics. Connections: Wi-Fi, BookOrbit, Services and extensions. System: Language, Device, Storage, Update, Diagnostics, About. No unexplained catch-all and no lost function |
| Fonts and icons | Keep Inter and the editorial ChareInk7 title direction. Qualify the 1-bit generation trial in ADR-0005; preserve coverage and reader engine |

In all cases, map each control to a real action and all submenus/return routes. Inventory inherited controls to ensure none are lost. Local library search is not to be confused with full-text search inside a book, which is deferred.

## First device feedback and acceptance

These findings were observed on photographs/reported by the owner during the first A4 test. They are not assumed to reproduce on Metalio. The exact local test build must be recorded before a before/after comparison.

| ID | Finding | Acceptance |
| --- | --- | --- |
| B4-UI-01 | Home cover small; excessive blank between resume action and reading stats; other readings compressed | Increase cover or rebalance within safe bounds, preserve readable buttons, customizable pages and useful spacing; do not cause overlap with navigation |
| B4-UI-02 | A reading at 100% coexists with a lifetime count of zero | Inspect local completion flag, fixture/history and statistics source. Define truthful display; do not overwrite user completion data or assume all 100% positions are completed |
| B4-UI-03 | Ambiguous reading streak label | Prefer an unambiguous FR/EN label for consecutive reading days, fit within metric cell and distinguish it from book series |
| B4-UI-04 | Library heading/controls consume too much height; covers small; last progress track/percentage approaches lower bar | Compact header and enlarge covers where space permits, reserve safe bottom margin and verify every row/grid at native dimensions. Maintain touch hit rectangles, focus and list/series modes |
| B4-UI-05 | BookOrbit has a large blank region and recent additions are absent | Distinguish unconfigured, offline, cache absent, no eligible recent additions and stale cache; show actionable honest state. Adapt spacing to actual content, keep history and catalog accessible; avoid pointless requests during paint |
| B4-UI-06 | Settings rows dense | Permit natural scrolling rather than shrinking fonts or targets to fit 13 rows; verify all categories and back paths on A4 and Metalio |
| B4-UI-07 | Physical safe area, alignment and reading comfort | Check rounded panel corners, bottom bar, separators, inverse text, accent coverage and focus. Measure native geometry, then confirm on the actual A4 |

Additional checks: date as well as time for old cached data, explicit denominator for reading averages, dictionary install path if no dictionaries exist, behaviour when font or smoothing changes. Use real fixture data; do not delete test-looking books or data to make the screen look cleaner.

## Alternatives and consequences

A new wholesale redesign would delay completion and risk losing working functionality; rejected for this cycle. Reusing the old geometry unchanged fails the observed device feedback. Adopt small content-aware layout changes with a shared visual hierarchy and independent target geometry. The 2-bit UI experiment and new book search are explicitly outside the current work.

## Verification and delivery

- Inventory actions and create a screen → action → destination → return/state matrix; map old routes to new routes and state any device restriction.
- Check native dimensions, actual font assets, local data, truncation, scroll limits, all language and relevant empty/error/offline states.
- Capture identical fixtures in both simulators with no interpolation; label the captures as simulation. Recreate the first A4 physical test on the exact corrected build and check usability and legibility in daylight and with frontlight where supported.
- Build both targets, run native, simulator and BookOrbit integration suites; compare generated-asset cost, OTA margin and affected performance against baseline.
- Produce revised editable screen specs and screenshots with commit/test provenance; cease treating conflicting R3 geometry as current for these screens. Retain old revisions.
- Owner accepts actual A4 results and any exceptions; Metalio remains unqualified until physical tests. No additional feature, branch or stable release is authorised by this RFC.
