# Battery indicator

![Battery states](battery-states.svg)

The gauge is filled to the exact level, from left to right, the same in the menus, the quick settings and the reader's status bar.

On the 24-unit grid: a shell with a 1.7-unit stroke, its terminal standing apart, and a fill that starts at x 5, y 8.65, is 6.7 high and 12.6 × level / 100 wide. The firmware draws it to whole pixels (`OrbitInkUi::drawBattery()`): a 2 px shell, the terminal 1 px away, and a margin around the fill of 1 px on the EEGO A4 and 2 px on the Metalio 4 Plus.

- 0%: no fill. Above 0%: at least one pixel.
- Unknown or invalid reading: an empty shell with a dash, never 0%.
- Charging: a solid bolt (`battery_charging`) beside the gauge, which keeps its level. Drawn only on real external power. When the reader's status bar is short of room, the percentage goes first, then the bolt.

Solid black, white on an inverse background. The exact percentage is authoritative. No animation. No change to battery sampling or power policy. `battery.svg` is the generic battery metric icon; the other levels are references, not files the firmware picks from.
