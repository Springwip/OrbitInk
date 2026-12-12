#pragma once
#if CROSSINK_SCALABLE_FONTS
#include <strings.h>

#include <cstddef>

class GfxRenderer;

// Built-in reader families: 0 = Lexend Deca (outlines in flash), 1 = Bitter.
// Bitter ships as an SD resource pack in /fonts/Bitter/ (or /.fonts/Bitter/)
// to free 421 KB of flash. The reader still offers it as a built-in choice;
// when the pack is absent, unreadable, incomplete or corrupt, the Bitter
// identities resolve to Lexend Deca and the saved choice is left untouched.
inline constexpr char kSdBuiltinFamilyName[] = "Bitter";
inline bool isSdBuiltinFamilyName(const char* name) { return name && strcasecmp(name, kSdBuiltinFamilyName) == 0; }

void ensureScalableBuiltinFamily(GfxRenderer& renderer, unsigned family);
int scalableBuiltinFontId(int legacyId);
int scalableBuiltinReaderFontId(unsigned family, unsigned points);
// Cheap presence probe of the Bitter pack (regular face), for menu labels.
bool scalableBuiltinSdPackPresent();
// True once the family's faces are open (Bitter: read from the SD pack).
bool scalableBuiltinFamilyReady(unsigned family);
// Bytes of built-in font data held in RAM (PSRAM on the devices): the inflated
// Lexend Deca faces plus the Bitter pack faces, for diagnostics and tests.
size_t scalableBuiltinResidentBytes();
// Drops the SD-backed Bitter faces and their renderer entries so the next
// ensureScalableBuiltinFamily() rereads the pack. Call under RenderLock.
void releaseScalableBuiltinSdFamily(GfxRenderer& renderer);
// Frees the built-in families the reader no longer shows, so two families never
// stay resident in PSRAM together: keepFamily is 0 (Lexend Deca), 1 (Bitter) or
// -1 when an SD card family is in use. Released families load again on demand.
// Call under RenderLock.
void releaseUnusedScalableBuiltins(GfxRenderer& renderer, int keepFamily);
#endif
