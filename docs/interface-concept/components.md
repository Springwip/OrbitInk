# Shared components — beta.4

Read [design tokens](design-system.md) and [native geometry](technical-layouts/beta4.json) together. JSON is authoritative for page rectangles, native baselines, semantic icon keys, state and action. Reuse OrbitInkTokens/OrbitInkUi, existing activities, assets and caches. No per-screen theme, arbitrary font or new SVG renderer.

| Component | Visual and interaction rules |
| --- | --- |
| Status | Clock, optional actual charging/Wi-Fi, exact battery percent and a gauge filled to the exact level. Noninteractive. Rule 1px. Use actual time and state. |
| Header | Serif main title, optional back at left and search/more at right. Action boxes are separate from icon drawing. One heading; no redundant subtitle. |
| Bottom navigation | Home / Books / BookOrbit / Settings; icon keys home/library/cloud_sync/settings. Solid 1px top line; only active 3/4px marker and bold label. Four equal hit cells; never behind scroll content. |
| Main book card | White paper; cover left, author/title/progress right; filled resume and separate outlined detail. Keep ratio, no crop; placeholder book icon and actual title for missing art. |
| Book rows | Cover 47×66 reference; separate row detail hit and quick play/download/info hit; title one-line measured ellipsis, source and progress; 80 reference px pitch. |
| Library grid | Two columns, 246×208 reference cells, 138×132 contain cover; title, author, actual progress. Scroll/paginate complete rows, no overlap. Keep book and series view/filter controls independently. |
| Segments | Contiguous equal cells, solid black selected, white others and 1px border. Internal boundaries drawn once, never doubled. |
| Primary and secondary buttons | Solid black/white label vs white/black outline. Text links unframed. 5/6px radius, 1px frame. Center measured icon+label group; icon-only action still labelled in focus/accessibility. Use exact hit rectangles, compact exceptions as specified. |
| Settings section and list row | Section title all caps Inter Bold, rule on same row; all line weights identical. Icon, label, optional right value then chevron. Entire row action; append next category after defined gap. Scroll naturally; full rows remain selectable. |
| Progress | 1px black frame, white remainder, black fill computed from known percentage. No gray track. Omit unknown progress, do not show invented 0. |
| Reader sheet | Bottom anchored, white opaque rectangle, top rule, title and chapter, supported quick actions, 2×3 action grid, Switch book fixed primary, Exit below. No main nav. |
| Dialog / state | Existing capability-aware controls. Empty/offline/error template gives real recovery, no fake data. Full-screen keyboard uses existing layout, not decorative UI. |

Settings subpages use the canonical row/picker template in JSON: right-aligned value, 44×24 reference toggle with 1px black frame and filled thumb, selected radio/check state (check asset). Use 96 reference px if a value needs two lines. Action and back semantics remain the RFC; preserve every setting and storage key. Other technical screens use their detailed existing R3 geometry, with these shared tokens overriding historic visual values. If a retained rectangle conflicts after font mapping, reflow its row, not the font.

Focus order follows logical reading order. Modal focus trapped until completion or cancellation. All actions and absent/disabled states refer to the existing activity or explicitly accepted RFC route. No disappearing function or duplicated state store.
