#pragma once
#include <strings.h>

#include <cstddef>

class GfxRenderer;

// Built-in reader families: 0 = Lexend Deca, 1 = Bitter (outlines in flash, the default).
// Lexend Deca, the default up to 1.1, is an SD resource pack in "/fonts/Lexend Deca/"
// (or /.fonts/), installed by Manage Fonts. The reader still offers it as a built-in
// choice; when the pack is absent, unreadable, incomplete or corrupt, its identities
// resolve to Bitter and the saved choice is left untouched.
inline constexpr char kSdBuiltinFamilyName[] = "Lexend Deca";
inline bool isSdBuiltinFamilyName(const char* name) { return name && strcasecmp(name, kSdBuiltinFamilyName) == 0; }
// A Bitter folder left on the card is the font the firmware already carries.
inline constexpr char kFlashFamilyName[] = "Bitter";
inline bool isFlashFamilyName(const char* name) { return name && strcasecmp(name, kFlashFamilyName) == 0; }

void ensureScalableBuiltinFamily(GfxRenderer& renderer, unsigned family);
int scalableBuiltinFontId(int legacyId);
int scalableBuiltinReaderFontId(unsigned family, unsigned points);
// Cheap presence probe of the Lexend Deca pack (regular face), for menu labels.
bool scalableBuiltinSdPackPresent();
// True once the family's faces are open (Lexend Deca: read from the SD pack).
bool scalableBuiltinFamilyReady(unsigned family);
// Bytes of built-in font data held in RAM (PSRAM on the devices): the inflated
// Bitter faces plus the Lexend Deca pack faces, for diagnostics and tests.
size_t scalableBuiltinResidentBytes();
// Drops the SD-backed Lexend Deca faces and their renderer entries so the next
// ensureScalableBuiltinFamily() rereads the pack. Call under RenderLock.
void releaseScalableBuiltinSdFamily(GfxRenderer& renderer);
// Frees the built-in families the reader no longer shows, so two families never
// stay resident in PSRAM together: keepFamily is 0 (Lexend Deca), 1 (Bitter) or
// -1 when an SD card family is in use. Released families load again on demand.
// Call under RenderLock.
void releaseUnusedScalableBuiltins(GfxRenderer& renderer, int keepFamily);
