# Component specifications R2

All dimensions in 552-unit portrait references; see responsive-layouts. Use existing UIThemeTokens.h and FreeInkUI line-height-derived primitives, no new UI framework. Define shared metrics once. In selected states use solid black/white inverse or clear outline/focus; no dither-only indication. Preserve physical focus and touch semantics, visual icon may be 26 px but hit rectangle 76×76 or larger. Non-action indicators do not require hitbox.

| Component | Required structure | Geometry and behavior |
|---|---|---|
| System status | time if available, battery, connectivity when needed | 46px visual band, noninteractive; no fictitious time |
| Header | title, back when nested, primary action | 42px title em; allow two lines; icon action hit 76×76; reserve width |
| Main navigation | four destinations, consistent icons + labels, active marker | bottom 80px, 4 equal 126px cells within margins; hidden in reading/context screens; navigation must be reachable by buttons as well as touch |
| Book resume | cover, title, author, progress, remaining if known | 130×184 cover box, aspect fit; entire section resumes book; title 2 lines minimum; actual time unavailable omit; never stretch cover |
| Grid tile | cover, title, author, state | 246px wide, 212px pitch; cover 116×150 box; labels wrap and increase tile height if necessary; paginate |
| List row | title + optional subtitle + optional right state | min 76px, larger if 2 lines; right value reserved, scroll rather than overlap |
| Category tile | label and actual count | 246×76; row-major focus; count may wrap or be secondary |
| Segmented selector | 2–3 choices | 76px target height; use stacked/paged alternative if long locale labels do not fit |
| Metric tile | label + large value + optional detail | 246×108; values 40px em; if long, wrap units or choose detail page |
| Chart | baseline, labeled period, actual values | simple rectangles/lines; no expensive AA, no invented percentages; 0 values distinct from unavailable |
| Button | primary filled / secondary outline | min 76px hit height; 22–26px labels, wrap or grow; disabled text + state |
| Progress | bounded track + numeric status | 7px line; if seekable separate 76px hit area; no fake percentages; static message if unknown |
| Toggle | label, current on/off, focus | min 76px row; state shown text or unambiguous shape |
| Dialog | title, reason, actions | fit safe viewport; long content scrollable, confirm/cancel always reachable; destructive default safe |
| Keyboard | existing layout, cursor, action keys | exceptional small key widths; validate physical accuracy, no overlapping hit boxes |
| Cover cache | actual thumbnail, fallback | bounded cache, load visible items, avoid new framebuffer and SD scans on draw |

Inter Bold for numeric emphasis, no additional IBM Plex Mono. Black/white fallback always legible; use subtle separators without low-contrast important text. Existing scale setting remains available. Each control has unique semantic action; no decorative click targets or hidden gestures as sole path.
