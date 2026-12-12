#include "ScalableBuiltins.h"
#if CROSSINK_SCALABLE_FONTS
#include <Arduino.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <Logging.h>

#include <cstdio>
#include <optional>

#include "../../src/ReaderFontSizeStep.h"
#include "../../src/fontIds.h"
#include "HalScalableFont.h"
#include "ScalableAssets.generated.h"
namespace {
constexpr unsigned kLexend = 0;
constexpr unsigned kBitter = 1;
std::optional<HalScalableFont> faces[8];
bool ready[2] = {};
// Bitter is read from the SD pack once per invalidation: a missing pack must
// not cost a directory probe on every reader entry.
bool sdAttempted = false;
// Content identity of the SD faces, so a replaced pack never reuses layouts.
uint32_t sdIdentity = 0;
const uint8_t* const assets[] = {lexenddeca_regularOutline, lexenddeca_boldOutline, lexenddeca_italicOutline,
                                 lexenddeca_bolditalicOutline};
constexpr size_t lengths[] = {sizeof(lexenddeca_regularOutline), sizeof(lexenddeca_boldOutline),
                              sizeof(lexenddeca_italicOutline), sizeof(lexenddeca_bolditalicOutline)};
// Style order matches EpdFontFamily: regular, bold, italic, bold italic.
constexpr const char* sdFaceFiles[] = {"Bitter-Regular.ttf", "Bitter-Bold.ttf", "Bitter-Italic.ttf",
                                       "Bitter-BoldItalic.ttf"};
constexpr const char* sdRoots[] = {"/.fonts", "/fonts"};
constexpr int ids[2][4] = {{LEXENDDECA_10_FONT_ID, LEXENDDECA_12_FONT_ID, LEXENDDECA_14_FONT_ID, LEXENDDECA_16_FONT_ID},
                           {BITTER_10_FONT_ID, BITTER_12_FONT_ID, BITTER_14_FONT_ID, BITTER_16_FONT_ID}};

// Lexend keeps the identities of the firmware that embedded both families
// (OutlineFingerprint still covers the Bitter pack files), so existing layout
// caches stay valid.
int hashedId(int id, unsigned family) {
  const uint32_t fingerprint = family == kBitter ? sdIdentity : OutlineFingerprint;
  const int result = int(uint32_t(id) ^ fingerprint ^ 0x53544600u ^ HalScalableFont::renderingRevision());
  return result ? result : 1;
}

unsigned effectiveFamily(unsigned family) { return family == kBitter && !ready[kBitter] ? kLexend : family; }

const char* findSdPackRoot() {
  char path[64];
  for (const char* candidate : sdRoots) {
    std::snprintf(path, sizeof(path), "%s/%s/%s", candidate, kSdBuiltinFamilyName, sdFaceFiles[0]);
    if (Storage.exists(path)) return candidate;
  }
  return nullptr;
}

bool openSdFaces() {
  const char* root = findSdPackRoot();
  char path[64];
  if (!root) {
    LOG_INF("TTF", "Bitter pack not found in /fonts/%s; using Lexend Deca", kSdBuiltinFamilyName);
    return false;
  }
  uint32_t identity = 2166136261u;
  for (unsigned style = 0; style < 4; ++style) {
    std::snprintf(path, sizeof(path), "%s/%s/%s", root, kSdBuiltinFamilyName, sdFaceFiles[style]);
    auto& face = faces[kBitter * 4 + style];
    face.emplace();
    // Auto keeps the face resident in PSRAM and closes the file: nothing stays
    // open on the card (USB Drive, web uploads) and glyph reads never hit SD.
    if (!face->openFile(path)) {
      LOG_ERR("TTF", "Bitter pack face unusable: %s", path);
      return false;
    }
    if (face->integrityMismatch() || !face->probeGlyph('T', 12)) {
      LOG_ERR("TTF", "Bitter pack face damaged: %s", path);
      return false;
    }
    identity = (identity ^ face->fingerprint()) * 16777619u;
  }
  sdIdentity = identity ? identity : 1;
  return true;
}

void registerFamily(GfxRenderer& renderer, unsigned family) {
  for (uint8_t points = ScalableContentMinPointSize; points <= ScalableContentMaxPointSize; ++points) {
    EpdFontFamily font(faces[family * 4]->atSize(points), faces[family * 4 + 1]->atSize(points),
                       faces[family * 4 + 2]->atSize(points), faces[family * 4 + 3]->atSize(points));
    renderer.insertFont(scalableBuiltinReaderFontId(family, points), font);
    for (unsigned size = 0; size < 4; ++size)
      if (points == 10 + size * 2) renderer.insertFont(ids[family][size], font);
  }
}

void registerRecovery(GfxRenderer& renderer, unsigned family) {
  const auto it = renderer.getFontMap().find(UI_12_FONT_ID);
  if (it == renderer.getFontMap().end()) return;
  for (unsigned size = 0; size < 4; ++size)
    // Recovery reader fonts must not borrow the selected UI font: the
    // latter can be released independently for selection/storage changes.
    renderer.insertFont(ids[family][size], it->second.withFallbackFonts(nullptr));
}

void resetFaces(unsigned family) {
  for (unsigned style = 0; style < 4; ++style) faces[family * 4 + style].reset();
}
}  // namespace

bool scalableBuiltinSdPackPresent() { return ready[kBitter] || findSdPackRoot() != nullptr; }

bool scalableBuiltinFamilyReady(const unsigned family) { return family < 2 && ready[family]; }

int scalableBuiltinFontId(int id) {
  for (unsigned f = 0; f < 2; ++f)
    for (unsigned s = 0; s < 4; ++s)
      if (ids[f][s] == id) {
        const unsigned family = effectiveFamily(f);
        return ready[family] ? hashedId(ids[family][s], family) : UI_12_FONT_ID;
      }
  return hashedId(id, kLexend);
}

int scalableBuiltinReaderFontId(unsigned family, unsigned points) {
  if (family >= 2) return UI_12_FONT_ID;
  family = effectiveFamily(family);
  if (!ready[family]) return UI_12_FONT_ID;
  // Preserve existing cache IDs for the original four sizes.
  for (unsigned s = 0; s < 4; ++s)
    if (points == 10 + s * 2) return hashedId(ids[family][s], family);
  return hashedId(0x54540000 | (family << 8) | points, family);
}

void ensureScalableBuiltinFamily(GfxRenderer& renderer, unsigned family) {
  ScalableFontAccess access;
  if (family >= 2 || ready[family]) return;
  if (family == kBitter) {
    if (!sdAttempted) {
      sdAttempted = true;
      const unsigned long started = millis();
      bool ok = openSdFaces();
      for (uint8_t points = ScalableContentMinPointSize; ok && points <= ScalableContentMaxPointSize; ++points)
        for (unsigned style = 0; ok && style < 4; ++style)
          if (!faces[kBitter * 4 + style]->atSize(points)) {
            LOG_ERR("TTF", "Bitter pack size %u unavailable", unsigned(points));
            ok = false;
          }
      if (ok) {
        ready[kBitter] = true;
        registerFamily(renderer, kBitter);
        LOG_INF("TTF", "Bitter loaded from the SD pack in %lu ms", millis() - started);
        return;
      }
      resetFaces(kBitter);
    }
    // Missing or damaged pack: Bitter identities resolve to Lexend Deca. The
    // saved preference is kept so the pack works again once it is restored.
    ensureScalableBuiltinFamily(renderer, kLexend);
    for (unsigned size = 0; size < 4; ++size) {
      const auto it = renderer.getFontMap().find(ids[kLexend][size]);
      if (it != renderer.getFontMap().end()) renderer.insertFont(ids[kBitter][size], it->second);
    }
    return;
  }
  bool ok = true;
  for (unsigned style = 0; style < 4; ++style) {
    faces[style].emplace();
    if (!faces[style]->openMemory(assets[style], lengths[style])) {
      ok = false;
      break;
    }
  }
  for (uint8_t points = ScalableContentMinPointSize; ok && points <= ScalableContentMaxPointSize; ++points)
    for (unsigned style = 0; ok && style < 4; ++style)
      if (!faces[style]->atSize(points)) {
        LOG_ERR("TTF", "Built-in size %u unavailable", unsigned(points));
        ok = false;
      }
  ready[kLexend] = ok;
  if (ok) {
    registerFamily(renderer, kLexend);
    return;
  }
  resetFaces(kLexend);
  LOG_ERR("TTF", "Built-in family unavailable; using UI recovery font");
  registerRecovery(renderer, kLexend);
}

void releaseScalableBuiltinSdFamily(GfxRenderer& renderer) {
  ScalableFontAccess access;
  if (!ready[kBitter] && !sdAttempted) return;
  if (ready[kBitter])
    for (uint8_t points = ScalableContentMinPointSize; points <= ScalableContentMaxPointSize; ++points)
      renderer.removeFont(scalableBuiltinReaderFontId(kBitter, points));
  // Also drops the Lexend aliases that a missing pack left under the Bitter IDs.
  for (const int id : ids[kBitter]) renderer.removeFont(id);
  ready[kBitter] = false;
  sdAttempted = false;
  resetFaces(kBitter);
  LOG_DBG("TTF", "Released the Bitter SD pack");
}
#endif
