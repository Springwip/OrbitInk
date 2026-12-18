# RFC-0001 appendix: beta.4 screen → action → destination → return matrix

Deliverable of B4-01 ([implementation plan](../IMPLEMENTATION.md)) for [RFC-0001](0001-beta4-interface.md); requirement P-07 ([design](../DESIGN.md)). Recorded against the beta.4 candidate reconciled on `develop` abd3615. Simulator inspection, not a physical qualification.

Input: touch (A4, Metalio) and buttons (focus). "Nav" is the Home / Books / BookOrbit / Settings bar, present on the four destinations and on series detail.

| Screen | Action | Destination | Return |
| --- | --- | --- | --- |
| Home | Cover, title or "Resume reading" | Reader (current book) | Exit from the reader menu → Home |
| Home | This week, Days in a row, Books finished | Statistics | Back → Home |
| Home | An item of Also reading (on the card) | Book sheet | Back → Home |
| Home | An item of Also reading (in progress on the server only) | Book sheet in the catalog | Back → Home |
| Home | See all | With an account: catalog "In progress"; without: Library | Back → Home |
| Home | BookOrbit account line | With an account: sync; without: account setup (catalog) | Back → Home |
| Home | Swipe / page dots (only with ≥ 2 pages) | Next custom page | Reverse swipe |
| Home | Long press on a tile (customisation) | Existing page editor | Back → Home |
| Library | All / Books / Series tab | Same screen, other view | — |
| Library | Sort, Status | Choice menu | Choice or Back → grid |
| Library | Grid / list | Same screen | — |
| Library | Options (sliders), Search | Library options, local search | Back → Library |
| Library | Book | Book sheet | Back → Library (view, selection, position kept) |
| Library | Series stack | Series detail (nav kept) | Back → previous view |
| Book sheet | Cover, text, Resume | Reader | → Home |
| Book sheet | Next volume under "In the series" | That volume's sheet | Back → Library |
| BookOrbit | Sync | Network restart, sync, back to Home | — |
| BookOrbit | Set up (no account) | Catalog / account setup | Back → hub |
| BookOrbit | Progress | Reader on the current book | → Home |
| BookOrbit | A recent addition | Book sheet in the catalog | Back → hub |
| BookOrbit | Synchronization history | History | Back → hub |
| BookOrbit | Catalog | Catalog | Back (root) or nav tab → hub |
| Reader | Menu: Contents | Contents (Chapters / Bookmarks / Notes) | Back → reader |
| Reader | Menu: Text | Text pane (size, line spacing, horizontal margins, text darkness, justification) | Close → reader |
| Reader | Menu: Bookmark | Adds / removes the bookmark | Stays in the reader |
| Reader | Menu: Dictionary | Lookup; without a dictionary → selection / installation guidance | Back → reader |
| Reader | Menu: Notes | Notes list (empty state when none) | Back → reader |
| Reader | Menu: Exit | Home | — |
| Reader | Menu: "…" | Former tabs (every other action) | Back → menu |
| Settings | Reading | Text, Page, Dictionaries, Reading information | Back → Reading → Settings (scroll position kept) |
| Settings | Display, Controls | Category | Back → Settings (scroll position kept) |
| Settings | Reading statistics, Services and extensions, Language and time, Device, Storage, Diagnostics | Sub-page | Back → Settings |
| Settings | Wi-Fi | Wi-Fi screen | Back → Settings |
| Settings | BookOrbit | BookOrbit settings | Back → Settings |
| Settings | Transfers | Transfer hub (portal, Calibre, hotspot, USB, OPDS, nearby, sync server) | Back → Home (open gap: should return to Settings) |
| Settings | Update, About | Updates page, About list | Back → Settings |
| Statistics | Week / Month / Year | Same screen, chosen period | Back → originating screen |
| Sleep (Agenda, when chosen) | Wake | Screen shown before sleep | — |
| Four destinations | Nav | Chosen destination | — |

Former routes: every action of the former reader-menu tabs stays under "…"; the former catch-all settings are spread over the families above (decision 1 of RFC-0001). No action removed.
