#pragma once
#if CROSSINK_SCALABLE_FONTS
#include <strings.h>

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
// Drops the SD-backed Bitter faces and their renderer entries so the next
// ensureScalableBuiltinFamily() rereads the pack. Call under RenderLock.
void releaseScalableBuiltinSdFamily(GfxRenderer& renderer);
#endif
