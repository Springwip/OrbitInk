#pragma once

class GfxRenderer;

// The firmware's built-in interface faces: Inter (small, UI 10, UI 12), the display and
// title roles, and the serif heading faces. Inter bitmaps ship deflated in flash.

// Inflates the Inter bitmaps once per run, before the first draw: PSRAM first, internal
// RAM as a last resort; a face that cannot be inflated borrows a working one.
void inflateUiFonts();
// Registers every interface face under its font ID.
void insertUiFonts(GfxRenderer& renderer);
