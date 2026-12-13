# Battery indicator — R3

![Battery states](battery-states.svg)

| Valid measured charge | Icon | Filled segments |
|---|---|---:|
| 0% | battery_empty | 0 |
| 1–33% | battery_low | 1 |
| 34–66% | battery_medium | 2 |
| 67–100% | battery_full | 3 |
| Unknown or invalid reading | battery_unknown | not applicable |

Same outline, terminal and three fixed segment slots for all known levels. Fill left to right, solid black (white on inverse background). Exact percentage is authoritative. Unknown data uses a dash and unknown icon, not 0%. Critical/low-power policy remains existing firmware behavior, independent of visual bucket. No animation. The lightning icon `battery_charging` is a separate charging-status glyph, drawn only when real charger state is known; never replace the level icon. Reserve a separate glyph or explicit charging text if header space is insufficient. Base battery.svg is a full-level alias for generic battery metric icons, not the dynamic state selector. At 16px rasterization preserve at least one white pixel between bars and shell; adjust monochrome raster hinting if necessary. Native one-bit and physical verification required. No change to battery sampling or power policy.
