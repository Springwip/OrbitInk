# Native geometry — beta.4

| Reader | Native portrait | Nominal ppi | Active area |
| --- | ---: | ---: | ---: |
| EEGO A4 | 552×768 | 238 | 58.91×81.96 mm |
| Metalio 4 Plus | 684×1216 | 297 | 58.50×104.00 mm |

The near-identical physical width means a common physical density (scale = 684/552 on Metalio). Round paired edges, never individual lengths. The [native JSON](technical-layouts/beta4.json) contains both fully resolved integer layouts. Metalio's additional height holds more content; the main footer is anchored at y1117 (A4 y688), not scaled from the A4 position. The scroll viewport ends 12 reference pixels above navigation. Content never overdraws fixed chrome; extend only the scroll content, preserve safe area and focus. First-frame settings uses last complete row; library uses complete grid rows, then row-wise scroll/page. Right scroll rail is 2 native px, black thumb with minimum 24 A4 / 30 Metalio, proportional length; hide when not scrolling.

For dynamic content: duplicate the recorded row/cell template at the documented pitch; conditional absent section collapses. Added title lines increase content height using recorded line step and shift following blocks; maintain primary action before synopsis. Preserve title, status and footer safe bounds. Larger UI scale, landscape and hardware calibration are explicit test cases: map content using same roles, measure actual safe insets, wrap/scroll rather than compress controls; do not assert a physical validation from the portrait preview.

All fixed separators are one native black pixel on both. Rounded corners use only explicit button radius. Hit rects, icon rects and visual text boxes are distinct. Normal actions aim at 76 reference pixels; explicit compact header/segment/quick action exceptions are given in JSON and must be physically qualified. Do not invent invisible overlapping targets. Hardware button focus uses the same actions and order; navigation follows verified capabilities.

Unchanged detailed R3 geometry is retained for Dictionary, Diagnostics, Annotations, Keyboard, Firmware, System and Web portal; use their exact source JSON and shared revised token roles. Audio remains Metalio research only and is not part of this delivery.
