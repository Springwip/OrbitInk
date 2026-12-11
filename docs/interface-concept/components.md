# Shared components — R3

Visual vectors and paired JSON are authoritative for exact per-element rectangles, text baseline targets, color, stroke, icon key, semantic action and focus order. No runtime SVG parser. Reuse OrbitInkTokens, existing primitives and caches. 

| Component | Visual rules | Reference geometry |
|---|---|---|
| Status | time, Wi-Fi, actual percentage, three-segment battery; charging separate | y0–46; see responsive-layouts; icons noninteractive |
| Header | Inter Bold title, optional subtitle, explicit Back/action | title 40px em; 76×76 actions |
| Navigation | Home / Library / BookOrbit / Settings; active 4px rule | bottom 80; 4×126 cells; 26px icons and 19px labels |
| Resume | dark ink card, book art, white title, progress, visual resume pill | x24 y142 w504 h220; entire card is one hit target; no nested duplicate actions |
| Metric | outlined card, icon, label, strong value, optional chart/dots | 246×116–120; 8px radius; 2px border; no shadow |
| Goal | icon, actual count, percent, 7px track | x24 y506 w504 h108; action conditional |
| Cover grid | two columns, original cover aspect fit; title/author/progress | cell 246×192; 108×132 cover box; paginate, never force cropped cover |
| Categories | icon, label, count, chevron | 246×76; 7px radius; row-major focus |
| Segments | solid selected and outline others, text contrast | height76; equal width; preserve selection |
| Buttons | filled primary, outline secondary; clear focus and disabled | normal min76; 5px radius, 23px label; independent 26px icon |
| Reader | panel not animated, action grid | bottom448 reference; 2 columns×4 rows, 246×76; close76 |
| List | icon, title, optional secondary, chevron/value | 76–96 row height; 2px divider; no overlap with footer |
| Keyboard | existing EN/FR layout; explicit space/delete/confirm | 76px row, ~50px ten-key pitch exception; validate physically |
| Empty/error | semantic icon + heading + explanation + actionable remedy | no decorative clutter, no fake loading percentage |

Icon geometry and individual exports: [library](../../assets/icons/README.md), [manifest](../../assets/icons/manifest.json), [battery](../../assets/icons/battery.md). Inverse state white on ink. Monochrome text black/white in production, gray only where supported and readable; use dither for surfaces only, never fine text. Use actual Inter/Inter Bold existing licensed resources; new glyph sizes only if measured and justified. No IBM Plex Mono. Exact element rectangles are layout proposals, text clipPaths protect reference SVG canvas but do not authorize clipping at runtime. Apply font-aware wrapping/paging and report deviations.
