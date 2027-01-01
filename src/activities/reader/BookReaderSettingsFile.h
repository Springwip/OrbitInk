#pragma once

// Per-book reader settings, stored as reader_settings.bin in the book's cache
// folder (format versions 1 to 17, unchanged by the move out of the reader).
//
// Every function that reads or writes the reader settings takes them as a
// parameter instead of reaching the global: the EPUB reader passes SETTINGS,
// including from its render path (Safe Mode and render-mode fallbacks), and
// keeps whatever locks it already holds. Loading captures the settings it is
// given as the starting point, which while a book is open are that book's
// applied values, not the global defaults.

#include <Epub/EpubRenderMode.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "CrossPointSettings.h"

namespace BookReaderSettingsFile {
constexpr uint16_t DEFAULT_AUTO_PAGE_TURN_INTERVAL_S = 30;
constexpr uint16_t MIN_AUTO_PAGE_TURN_INTERVAL_S = 5;
constexpr uint16_t MAX_AUTO_PAGE_TURN_INTERVAL_S = 120;
constexpr char READER_SETTINGS_FILE_NAME[] = "/reader_settings.bin";

struct ReaderSettingsSnapshot {
  uint8_t fontFamily = 0;
  uint8_t readerFontPointSize = 14;
  uint8_t lineHeightPercent = 100;
  uint8_t wordSpacing = 0;
  uint8_t characterSpacing = 5;
  uint8_t orientation = 0;
  uint8_t screenMarginVertical = 5;
  uint8_t screenMarginHorizontal = 5;
  uint8_t publisherPageNumbers = 0;
  uint8_t paragraphAlignment = 0;
  uint8_t embeddedStyle = 1;
  uint8_t publisherFonts = 0;
  uint8_t hyphenationEnabled = 0;
  uint8_t textAntiAliasing = 1;
  uint8_t textDarkness = 0;
  uint8_t ruledLines = 0;
  uint8_t twoToneTextAA = 0;
  uint8_t imageRendering = 0;
  uint8_t imageGrayscale = 1;
  uint8_t extraParagraphSpacing = 1;
  uint8_t forceParagraphIndents = 0;
  uint8_t focusReadingEnabled = 0;
  uint8_t guideReadingEnabled = 0;
  uint8_t epubRenderMode = 0;
  uint8_t indexingMethod = CrossPointSettings::INDEXING_FULL_SECTION;
  char sdFontFamilyName[64] = "";
};

struct BookReaderSettingsData {
  bool hasAutoPageTurnInterval = false;
  uint16_t autoPageTurnSeconds = 0;
  bool hasCustomReaderSettings = false;
  uint32_t readerSettingsOverrideMask = 0;
  bool hasSafeModeOverride = false;
  bool hasRenderModeOverride = false;
  bool hasDictionaryFontOverride = false;
  uint8_t renderMode = 0;
  // Fixed-size per-book state lives inside the already heap-owned reader
  // activity. It avoids a separate string allocation during dictionary use.
  char dictionarySdFontFamilyName[64] = "";
  // Zero follows the reader's current physical point size.
  uint8_t dictionaryFontPointSize = 0;
  uint8_t wordHoldAction = CrossPointSettings::WORD_HOLD_USE_GLOBAL;
  // The card did not give the record: these are defaults, and saving them is refused.
  bool unreadable = false;
  ReaderSettingsSnapshot readerSettings;
};

enum class ReadStatus : uint8_t { Missing, Loaded, Invalid, Unreadable };

inline EpubRenderMode normalizeRenderMode(const uint8_t rawMode) {
  return isValidEpubRenderMode(rawMode) ? static_cast<EpubRenderMode>(rawMode) : EpubRenderMode::OrbitInkDefault;
}

inline uint8_t normalizeRenderModeRaw(const uint8_t rawMode) {
  return static_cast<uint8_t>(normalizeRenderMode(rawMode));
}

constexpr std::array<uint8_t ReaderSettingsSnapshot::*, 24> READER_SETTING_FIELDS = {
    &ReaderSettingsSnapshot::fontFamily,
    &ReaderSettingsSnapshot::readerFontPointSize,
    &ReaderSettingsSnapshot::lineHeightPercent,
    &ReaderSettingsSnapshot::wordSpacing,
    &ReaderSettingsSnapshot::orientation,
    &ReaderSettingsSnapshot::screenMarginVertical,
    &ReaderSettingsSnapshot::screenMarginHorizontal,
    &ReaderSettingsSnapshot::publisherPageNumbers,
    &ReaderSettingsSnapshot::paragraphAlignment,
    &ReaderSettingsSnapshot::embeddedStyle,
    &ReaderSettingsSnapshot::hyphenationEnabled,
    &ReaderSettingsSnapshot::textAntiAliasing,
    &ReaderSettingsSnapshot::imageRendering,
    &ReaderSettingsSnapshot::extraParagraphSpacing,
    &ReaderSettingsSnapshot::forceParagraphIndents,
    &ReaderSettingsSnapshot::focusReadingEnabled,
    &ReaderSettingsSnapshot::guideReadingEnabled,
    &ReaderSettingsSnapshot::indexingMethod,
    &ReaderSettingsSnapshot::imageGrayscale,
    &ReaderSettingsSnapshot::characterSpacing,
    &ReaderSettingsSnapshot::publisherFonts,
    &ReaderSettingsSnapshot::textDarkness,
    &ReaderSettingsSnapshot::twoToneTextAA,
    &ReaderSettingsSnapshot::ruledLines,
};
// Preserve the existing SD-family bit when appending the new field.
constexpr uint32_t SD_FONT_FAMILY_OVERRIDE = 1U << 19;
constexpr uint32_t CHARACTER_SPACING_OVERRIDE = 1U << 20;
constexpr uint32_t PUBLISHER_FONTS_OVERRIDE = 1U << 21;
constexpr uint32_t TEXT_DARKNESS_OVERRIDE = 1U << 22;
constexpr uint32_t TWO_TONE_TEXT_AA_OVERRIDE = 1U << 23;
constexpr uint32_t RULED_LINES_OVERRIDE = 1U << 24;
constexpr uint32_t ALL_READER_SETTING_OVERRIDES = (RULED_LINES_OVERRIDE << 1) - 1;
constexpr uint32_t readerSettingBit(size_t index) { return 1U << (index < 19 ? index : index + 1); }
constexpr uint32_t READER_FONT_OVERRIDES = (1U << 0) | (1U << 1) | SD_FONT_FAMILY_OVERRIDE;
constexpr uint32_t IMAGE_GRAYSCALE_OVERRIDE = 1U << 18;
// Text AA and image grayscale change drawing, not saved line/page layout.
constexpr uint32_t READER_LAYOUT_SETTING_OVERRIDES =
    ALL_READER_SETTING_OVERRIDES &
    ~((1U << 11) | IMAGE_GRAYSCALE_OVERRIDE | TEXT_DARKNESS_OVERRIDE | TWO_TONE_TEXT_AA_OVERRIDE);
constexpr uint32_t SAFE_MODE_SETTING_OVERRIDES = (1U << 9) | (1U << 15) | (1U << 16);

uint16_t clampAutoPageTurnIntervalSeconds(uint16_t seconds);

void captureReaderSettings(const CrossPointSettings& settings, ReaderSettingsSnapshot& out);
void applyReaderSettings(CrossPointSettings& settings, const ReaderSettingsSnapshot& in);
uint32_t changedReaderSettingsMask(const ReaderSettingsSnapshot& current, const ReaderSettingsSnapshot& global);
void applyReaderSettingsOverrides(ReaderSettingsSnapshot& target, const ReaderSettingsSnapshot& book, uint32_t mask);

BookReaderSettingsData loadBookReaderSettingsFile(const CrossPointSettings& settings, const std::string& cachePath,
                                                  ReadStatus* status = nullptr);
bool saveBookReaderSettingsFile(const std::string& cachePath, const BookReaderSettingsData& data);
bool saveBookRenderModeForCache(const CrossPointSettings& settings, const std::string& cachePath, uint8_t renderMode);
bool saveSafeModeReaderSettingsForCache(const CrossPointSettings& settings, const std::string& cachePath);

class ScopedReaderSettingsRestore {
 public:
  explicit ScopedReaderSettingsRestore(CrossPointSettings& target) : settings(target) {
    captureReaderSettings(settings, snapshot);
  }
  ~ScopedReaderSettingsRestore() { applyReaderSettings(settings, snapshot); }

 private:
  CrossPointSettings& settings;
  ReaderSettingsSnapshot snapshot;
};

}  // namespace BookReaderSettingsFile
