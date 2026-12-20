#include "BookReaderSettingsFile.h"

#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>

#include "SdCardFontSystem.h"

namespace BookReaderSettingsFile {
namespace {
constexpr uint8_t LEGACY_READER_SETTINGS_FILE_VERSION = 1;
constexpr uint8_t PRE_WORD_SPACING_READER_SETTINGS_FILE_VERSION = 2;
constexpr uint8_t PRE_INDEXING_METHOD_READER_SETTINGS_FILE_VERSION = 3;
constexpr uint8_t PRE_DICTIONARY_FONT_READER_SETTINGS_FILE_VERSION = 4;
constexpr uint8_t PRE_POINT_SIZE_READER_SETTINGS_FILE_VERSION = 5;
constexpr uint8_t PRE_DICTIONARY_FONT_SIZE_READER_SETTINGS_FILE_VERSION = 6;
constexpr uint8_t PRE_SPLIT_SCREEN_MARGIN_READER_SETTINGS_FILE_VERSION = 7;
constexpr uint8_t PRE_GLOBAL_DARK_MODE_READER_SETTINGS_FILE_VERSION = 8;
constexpr uint8_t PRE_FIELD_OVERRIDES_READER_SETTINGS_FILE_VERSION = 9;
constexpr uint8_t PRE_IMAGE_GRAYSCALE_READER_SETTINGS_FILE_VERSION = 10;
constexpr uint8_t PRE_CHARACTER_SPACING_READER_SETTINGS_FILE_VERSION = 11;
constexpr uint8_t PRE_PUBLISHER_FONTS_READER_SETTINGS_FILE_VERSION = 12;
constexpr uint8_t PRE_TEXT_DARKNESS_READER_SETTINGS_FILE_VERSION = 13;
constexpr uint8_t PRE_TWO_TONE_AA_READER_SETTINGS_FILE_VERSION = 14;
constexpr uint8_t PRE_RULED_LINES_READER_SETTINGS_FILE_VERSION = 15;
constexpr uint8_t PRE_WORD_HOLD_ACTION_READER_SETTINGS_FILE_VERSION = 16;
constexpr uint8_t READER_SETTINGS_FILE_VERSION = 17;
constexpr uint8_t READER_SETTINGS_FLAG_CUSTOM = 1 << 0;
constexpr uint8_t READER_SETTINGS_FLAG_AUTO_PAGE_TURN = 1 << 1;
constexpr uint8_t READER_SETTINGS_FLAG_RENDER_MODE = 1 << 2;
constexpr uint8_t READER_SETTINGS_FLAG_DICTIONARY_FONT = 1 << 3;
constexpr uint8_t READER_SETTINGS_FLAG_SAFE_MODE = 1 << 4;

bool readExact(FsFile& file, void* data, const size_t size) { return file.read(data, size) == static_cast<int>(size); }

bool writeExact(FsFile& file, const void* data, const size_t size) { return file.write(data, size) == size; }

bool readU8(FsFile& file, uint8_t& value) { return readExact(file, &value, sizeof(value)); }

bool writeU8(FsFile& file, const uint8_t value) { return writeExact(file, &value, sizeof(value)); }

bool readU16(FsFile& file, uint16_t& value) {
  uint8_t data[2] = {};
  if (!readExact(file, data, sizeof(data))) return false;
  value = static_cast<uint16_t>(data[0]) | (static_cast<uint16_t>(data[1]) << 8);
  return true;
}

bool writeU16(FsFile& file, const uint16_t value) {
  const uint8_t data[2] = {static_cast<uint8_t>(value & 0xFF), static_cast<uint8_t>((value >> 8) & 0xFF)};
  return writeExact(file, data, sizeof(data));
}

bool readU32(FsFile& file, uint32_t& value) {
  uint8_t data[4] = {};
  if (!readExact(file, data, sizeof(data))) return false;
  value = static_cast<uint32_t>(data[0]) | (static_cast<uint32_t>(data[1]) << 8) |
          (static_cast<uint32_t>(data[2]) << 16) | (static_cast<uint32_t>(data[3]) << 24);
  return true;
}

bool writeU32(FsFile& file, const uint32_t value) {
  const uint8_t data[4] = {static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8),
                           static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 24)};
  return writeExact(file, data, sizeof(data));
}

bool readReaderSettingsSnapshot(FsFile& file, ReaderSettingsSnapshot& out, const bool includesWordSpacing,
                                const bool includesIndexingMethod, const bool includesSplitScreenMargins,
                                const bool includesLegacyReaderDarkMode) {
  if (!(readU8(file, out.fontFamily) && readU8(file, out.readerFontPointSize) && readU8(file, out.lineHeightPercent) &&
        (!includesWordSpacing || readU8(file, out.wordSpacing)) && readU8(file, out.orientation))) {
    return false;
  }

  uint8_t legacyScreenMargin = CrossPointSettings::MIN_SCREEN_MARGIN;
  const bool marginsRead = includesSplitScreenMargins
                               ? readU8(file, out.screenMarginVertical) && readU8(file, out.screenMarginHorizontal)
                               : readU8(file, legacyScreenMargin);
  if (!includesSplitScreenMargins) {
    out.screenMarginVertical = legacyScreenMargin;
    out.screenMarginHorizontal = legacyScreenMargin;
  }
  // Versions 2-8 wrote a per-book Dark Mode byte. Consume it to preserve
  // their remaining reader settings, but never let one book change the
  // global display inversion setting.
  uint8_t discardedLegacyReaderDarkMode = 0;
  if (!(marginsRead && readU8(file, out.publisherPageNumbers) && readU8(file, out.paragraphAlignment) &&
        readU8(file, out.embeddedStyle) && readU8(file, out.hyphenationEnabled) && readU8(file, out.textAntiAliasing) &&
        (!includesLegacyReaderDarkMode || readU8(file, discardedLegacyReaderDarkMode)) &&
        readU8(file, out.imageRendering) && readU8(file, out.extraParagraphSpacing) &&
        readU8(file, out.forceParagraphIndents) && readU8(file, out.focusReadingEnabled) &&
        readU8(file, out.guideReadingEnabled))) {
    return false;
  }
  if (!readU8(file, out.epubRenderMode)) {
    return false;
  }
  out.epubRenderMode = normalizeRenderModeRaw(out.epubRenderMode);
  if (includesIndexingMethod && !readU8(file, out.indexingMethod)) {
    return false;
  }
  return readExact(file, out.sdFontFamilyName, sizeof(out.sdFontFamilyName));
}

bool writeReaderSettingsSnapshot(FsFile& file, const ReaderSettingsSnapshot& in) {
  return writeU8(file, in.fontFamily) && writeU8(file, in.readerFontPointSize) && writeU8(file, in.lineHeightPercent) &&
         writeU8(file, std::min<uint8_t>(in.wordSpacing, CrossPointSettings::MAX_WORD_SPACING)) &&
         writeU8(file, in.orientation) && writeU8(file, in.screenMarginVertical) &&
         writeU8(file, in.screenMarginHorizontal) && writeU8(file, in.publisherPageNumbers) &&
         writeU8(file, in.paragraphAlignment) && writeU8(file, in.embeddedStyle) &&
         writeU8(file, in.hyphenationEnabled) && writeU8(file, in.textAntiAliasing) &&
         writeU8(file, in.imageRendering) && writeU8(file, in.extraParagraphSpacing) &&
         writeU8(file, in.forceParagraphIndents) && writeU8(file, in.focusReadingEnabled) &&
         writeU8(file, in.guideReadingEnabled) && writeU8(file, normalizeRenderModeRaw(in.epubRenderMode)) &&
         writeU8(file, in.indexingMethod < CrossPointSettings::INDEXING_METHOD_COUNT
                           ? in.indexingMethod
                           : CrossPointSettings::INDEXING_FULL_SECTION) &&
         writeExact(file, in.sdFontFamilyName, sizeof(in.sdFontFamilyName));
}
}  // namespace

uint16_t clampAutoPageTurnIntervalSeconds(const uint16_t seconds) {
  return std::clamp(seconds, MIN_AUTO_PAGE_TURN_INTERVAL_S, MAX_AUTO_PAGE_TURN_INTERVAL_S);
}

void captureReaderSettings(const CrossPointSettings& settings, ReaderSettingsSnapshot& out) {
  out.fontFamily = settings.fontFamily;
  out.readerFontPointSize = settings.readerFontPointSize;
  out.lineHeightPercent = settings.lineHeightPercent;
  out.wordSpacing = settings.wordSpacing;
  out.characterSpacing = settings.characterSpacing;
  out.orientation = settings.orientation;
  out.screenMarginVertical = settings.screenMarginVertical;
  out.screenMarginHorizontal = settings.screenMarginHorizontal;
  out.publisherPageNumbers = settings.publisherPageNumbers;
  out.paragraphAlignment = settings.paragraphAlignment;
  out.embeddedStyle = settings.embeddedStyle;
  out.publisherFonts = settings.publisherFonts;
  out.hyphenationEnabled = settings.hyphenationEnabled;
  out.textAntiAliasing = settings.textAntiAliasing;
  out.twoToneTextAA = settings.twoToneTextAA;
  out.textDarkness = settings.textDarkness;
  out.ruledLines = settings.ruledLines;
  out.imageRendering = settings.imageRendering;
  out.imageGrayscale = settings.imageGrayscale;
  out.extraParagraphSpacing = settings.extraParagraphSpacing;
  out.forceParagraphIndents = settings.forceParagraphIndents;
  out.focusReadingEnabled = settings.focusReadingEnabled;
  out.guideReadingEnabled = settings.guideReadingEnabled;
  out.epubRenderMode = normalizeRenderModeRaw(settings.epubRenderMode);
  out.indexingMethod = settings.indexingMethod;
  std::strncpy(out.sdFontFamilyName, settings.sdFontFamilyName, sizeof(out.sdFontFamilyName) - 1);
  out.sdFontFamilyName[sizeof(out.sdFontFamilyName) - 1] = '\0';
}

void applyReaderSettings(CrossPointSettings& settings, const ReaderSettingsSnapshot& in) {
  settings.fontFamily = in.fontFamily < CrossPointSettings::BUILTIN_FONT_COUNT ? in.fontFamily : settings.fontFamily;
  std::strncpy(settings.sdFontFamilyName, in.sdFontFamilyName, sizeof(settings.sdFontFamilyName) - 1);
  settings.sdFontFamilyName[sizeof(settings.sdFontFamilyName) - 1] = '\0';
  if (in.readerFontPointSize < CrossPointSettings::MIN_READER_FONT_POINT_SIZE) {
    if (in.sdFontFamilyName[0] != '\0') {
      settings.readerFontPointSize = sdFontSystem.resolveLegacySizeStep(in.sdFontFamilyName, in.readerFontPointSize);
    } else {
      settings.readerFontPointSize = CrossPointSettings::getReaderFontPointSize(
          static_cast<CrossPointSettings::FONT_SIZE>(in.readerFontPointSize));
    }
  } else {
    settings.readerFontPointSize = in.readerFontPointSize;
  }
  settings.lineHeightPercent = CrossPointSettings::clampedLineHeightPercent(in.lineHeightPercent);
  settings.wordSpacing = std::min<uint8_t>(in.wordSpacing, CrossPointSettings::MAX_WORD_SPACING);
  settings.characterSpacing = std::min<uint8_t>(in.characterSpacing, CrossPointSettings::MAX_CHARACTER_SPACING);
  settings.orientation = in.orientation < CrossPointSettings::ORIENTATION_COUNT ? in.orientation : settings.orientation;
  settings.screenMarginVertical = std::clamp<uint8_t>(in.screenMarginVertical, CrossPointSettings::MIN_SCREEN_MARGIN,
                                                      CrossPointSettings::MAX_SCREEN_MARGIN);
  settings.screenMarginHorizontal = std::clamp<uint8_t>(
      in.screenMarginHorizontal, CrossPointSettings::MIN_SCREEN_MARGIN, CrossPointSettings::MAX_SCREEN_MARGIN);
  settings.publisherPageNumbers = in.publisherPageNumbers ? 1 : 0;
  settings.paragraphAlignment = in.paragraphAlignment < CrossPointSettings::PARAGRAPH_ALIGNMENT_COUNT
                                    ? in.paragraphAlignment
                                    : settings.paragraphAlignment;
  settings.embeddedStyle = in.embeddedStyle ? 1 : 0;
  settings.publisherFonts = in.publisherFonts <= static_cast<uint8_t>(PublisherFonts::All) ? in.publisherFonts : 0;
  settings.hyphenationEnabled = in.hyphenationEnabled ? 1 : 0;
  settings.textAntiAliasing = in.textAntiAliasing ? 1 : 0;
  settings.twoToneTextAA = in.twoToneTextAA != 0;
  settings.textDarkness = in.textDarkness <= 2 ? in.textDarkness : 0;
  settings.ruledLines = in.ruledLines <= 3 ? in.ruledLines : 0;
  settings.imageRendering =
      in.imageRendering < CrossPointSettings::IMAGE_RENDERING_COUNT ? in.imageRendering : settings.imageRendering;
  settings.imageGrayscale = in.imageGrayscale ? 1 : 0;
  settings.extraParagraphSpacing = in.extraParagraphSpacing ? 1 : 0;
  settings.forceParagraphIndents = in.forceParagraphIndents ? 1 : 0;
  settings.focusReadingEnabled = in.focusReadingEnabled ? 1 : 0;
  settings.guideReadingEnabled = in.guideReadingEnabled ? 1 : 0;
  settings.epubRenderMode = normalizeRenderModeRaw(in.epubRenderMode);
  settings.indexingMethod = in.indexingMethod < CrossPointSettings::INDEXING_METHOD_COUNT
                                ? in.indexingMethod
                                : CrossPointSettings::INDEXING_FULL_SECTION;
}

uint32_t changedReaderSettingsMask(const ReaderSettingsSnapshot& current, const ReaderSettingsSnapshot& global) {
  uint32_t mask = 0;
  for (size_t i = 0; i < READER_SETTING_FIELDS.size(); ++i) {
    const auto field = READER_SETTING_FIELDS[i];
    if (current.*field != global.*field) mask |= readerSettingBit(i);
  }
  if (std::strcmp(current.sdFontFamilyName, global.sdFontFamilyName) != 0) mask |= SD_FONT_FAMILY_OVERRIDE;
  return mask;
}

void applyReaderSettingsOverrides(ReaderSettingsSnapshot& target, const ReaderSettingsSnapshot& book,
                                  const uint32_t mask) {
  for (size_t i = 0; i < READER_SETTING_FIELDS.size(); ++i) {
    if (mask & readerSettingBit(i)) {
      const auto field = READER_SETTING_FIELDS[i];
      target.*field = book.*field;
    }
  }
  if (mask & SD_FONT_FAMILY_OVERRIDE) {
    std::memcpy(target.sdFontFamilyName, book.sdFontFamilyName, sizeof(target.sdFontFamilyName));
  }
}

BookReaderSettingsData loadBookReaderSettingsFile(const CrossPointSettings& settings, const std::string& cachePath,
                                                  ReadStatus* status) {
  if (status) *status = ReadStatus::Invalid;
  BookReaderSettingsData data;
  captureReaderSettings(settings, data.readerSettings);
  std::strncpy(data.dictionarySdFontFamilyName, settings.dictionarySdFontFamilyName,
               sizeof(data.dictionarySdFontFamilyName) - 1);
  data.dictionarySdFontFamilyName[sizeof(data.dictionarySdFontFamilyName) - 1] = '\0';
  data.dictionaryFontPointSize = settings.dictionaryFontPointSize;

  FsFile file;
  if (!Storage.openFileForRead("ERS", cachePath + READER_SETTINGS_FILE_NAME, file)) {
    if (status && !Storage.exists((cachePath + READER_SETTINGS_FILE_NAME).c_str())) *status = ReadStatus::Missing;
    return data;
  }

  uint8_t version = 0;
  if (!readU8(file, version)) {
    file.close();
    LOG_DBG("ERS", "Reader settings missing version, using defaults");
    return data;
  }

  if (version == LEGACY_READER_SETTINGS_FILE_VERSION) {
    uint16_t seconds = 0;
    const bool valid = readU16(file, seconds);
    if (valid && seconds != 0) {
      data.hasAutoPageTurnInterval = true;
      data.autoPageTurnSeconds = clampAutoPageTurnIntervalSeconds(seconds);
    }
    file.close();
    if (status) *status = valid ? ReadStatus::Loaded : ReadStatus::Invalid;
    return data;
  }

  if (version != PRE_WORD_SPACING_READER_SETTINGS_FILE_VERSION &&
      version != PRE_INDEXING_METHOD_READER_SETTINGS_FILE_VERSION &&
      version != PRE_DICTIONARY_FONT_READER_SETTINGS_FILE_VERSION &&
      version != PRE_POINT_SIZE_READER_SETTINGS_FILE_VERSION &&
      version != PRE_DICTIONARY_FONT_SIZE_READER_SETTINGS_FILE_VERSION &&
      version != PRE_SPLIT_SCREEN_MARGIN_READER_SETTINGS_FILE_VERSION &&
      version != PRE_GLOBAL_DARK_MODE_READER_SETTINGS_FILE_VERSION &&
      version != PRE_FIELD_OVERRIDES_READER_SETTINGS_FILE_VERSION &&
      version != PRE_IMAGE_GRAYSCALE_READER_SETTINGS_FILE_VERSION &&
      version != PRE_CHARACTER_SPACING_READER_SETTINGS_FILE_VERSION &&
      version != PRE_PUBLISHER_FONTS_READER_SETTINGS_FILE_VERSION &&
      version != PRE_TEXT_DARKNESS_READER_SETTINGS_FILE_VERSION &&
      version != PRE_TWO_TONE_AA_READER_SETTINGS_FILE_VERSION &&
      version != PRE_RULED_LINES_READER_SETTINGS_FILE_VERSION &&
      version != PRE_WORD_HOLD_ACTION_READER_SETTINGS_FILE_VERSION && version != READER_SETTINGS_FILE_VERSION) {
    file.close();
    LOG_DBG("ERS", "Reader settings version mismatch, using defaults");
    return data;
  }

  uint8_t flags = 0;
  uint16_t seconds = 0;
  uint8_t renderMode = static_cast<uint8_t>(EpubRenderMode::OrbitInkDefault);
  ReaderSettingsSnapshot snapshot;
  // Version 2 books inherit the current global indexing method instead of
  // silently changing modes when their older custom settings are loaded.
  snapshot.indexingMethod = data.readerSettings.indexingMethod;
  bool ok = readU8(file, flags) && readU16(file, seconds);
  if (ok) {
    ok = readU8(file, renderMode);
  }
  if (ok) {
    ok = readReaderSettingsSnapshot(file, snapshot, version >= PRE_INDEXING_METHOD_READER_SETTINGS_FILE_VERSION,
                                    version >= PRE_DICTIONARY_FONT_READER_SETTINGS_FILE_VERSION,
                                    version >= PRE_GLOBAL_DARK_MODE_READER_SETTINGS_FILE_VERSION,
                                    version <= PRE_GLOBAL_DARK_MODE_READER_SETTINGS_FILE_VERSION);
  }
  // Read into locals: a truncated or damaged file must leave the global dictionary font
  // in data, not a name or size read halfway (they are only taken once the whole file read).
  char dictionaryFontName[sizeof(data.dictionarySdFontFamilyName)] = "";
  uint8_t dictionaryFontPointSize = data.dictionaryFontPointSize;
  const bool hasDictionaryFontName = version >= PRE_POINT_SIZE_READER_SETTINGS_FILE_VERSION;
  if (ok && hasDictionaryFontName) {
    ok = readExact(file, dictionaryFontName, sizeof(dictionaryFontName));
  }
  if (ok && version >= PRE_SPLIT_SCREEN_MARGIN_READER_SETTINGS_FILE_VERSION) {
    ok = readU8(file, dictionaryFontPointSize);
  }
  uint32_t overrideMask = 0;
  if (ok && version >= PRE_IMAGE_GRAYSCALE_READER_SETTINGS_FILE_VERSION) {
    const uint32_t validMask = version == PRE_IMAGE_GRAYSCALE_READER_SETTINGS_FILE_VERSION     ? (1U << 19) - 1
                               : version == PRE_CHARACTER_SPACING_READER_SETTINGS_FILE_VERSION ? (1U << 20) - 1
                               : version == PRE_PUBLISHER_FONTS_READER_SETTINGS_FILE_VERSION   ? (1U << 21) - 1
                               : version == PRE_TEXT_DARKNESS_READER_SETTINGS_FILE_VERSION     ? (1U << 22) - 1
                               : version == PRE_TWO_TONE_AA_READER_SETTINGS_FILE_VERSION       ? (1U << 23) - 1
                               : version == PRE_RULED_LINES_READER_SETTINGS_FILE_VERSION       ? (1U << 24) - 1
                                                                                         : ALL_READER_SETTING_OVERRIDES;
    ok = readU32(file, overrideMask) && (overrideMask & ~validMask) == 0;
    if (version == PRE_IMAGE_GRAYSCALE_READER_SETTINGS_FILE_VERSION) {
      // Version 10 used bit 18 for the SD font; the added field moves it to bit 19.
      const bool hasSdFontOverride = (overrideMask & (1U << 18)) != 0;
      overrideMask &= ~(1U << 18);
      if (hasSdFontOverride) overrideMask |= SD_FONT_FAMILY_OVERRIDE;
    }
  }
  if (ok && version >= PRE_CHARACTER_SPACING_READER_SETTINGS_FILE_VERSION) {
    ok = readU8(file, snapshot.imageGrayscale);
  }
  if (ok && version >= PRE_PUBLISHER_FONTS_READER_SETTINGS_FILE_VERSION) {
    ok = readU8(file, snapshot.characterSpacing) &&
         snapshot.characterSpacing <= CrossPointSettings::MAX_CHARACTER_SPACING;
  }
  if (ok && version >= PRE_TEXT_DARKNESS_READER_SETTINGS_FILE_VERSION) {
    ok = readU8(file, snapshot.publisherFonts) && snapshot.publisherFonts <= static_cast<uint8_t>(PublisherFonts::All);
  }
  if (ok && version >= PRE_TWO_TONE_AA_READER_SETTINGS_FILE_VERSION) {
    ok = readU8(file, snapshot.textDarkness) && snapshot.textDarkness <= 2;
  }
  if (ok && version >= PRE_RULED_LINES_READER_SETTINGS_FILE_VERSION) {
    ok = readU8(file, snapshot.twoToneTextAA) && snapshot.twoToneTextAA <= 1;
  }
  if (ok && version >= PRE_WORD_HOLD_ACTION_READER_SETTINGS_FILE_VERSION) {
    ok = readU8(file, snapshot.ruledLines) && snapshot.ruledLines <= 3;
  }
  uint8_t wordHoldAction = CrossPointSettings::WORD_HOLD_USE_GLOBAL;
  if (ok && version >= READER_SETTINGS_FILE_VERSION) {
    ok = readU8(file, wordHoldAction);
  }
  file.close();
  if (!ok) {
    LOG_ERR("ERS", "Reader settings file is truncated, using defaults");
    return data;
  }
  if (hasDictionaryFontName)
    std::memcpy(data.dictionarySdFontFamilyName, dictionaryFontName, sizeof(dictionaryFontName));
  data.dictionaryFontPointSize = dictionaryFontPointSize;

  if ((flags & READER_SETTINGS_FLAG_AUTO_PAGE_TURN) && seconds != 0) {
    data.hasAutoPageTurnInterval = true;
    data.autoPageTurnSeconds = clampAutoPageTurnIntervalSeconds(seconds);
  }
  if (flags & READER_SETTINGS_FLAG_CUSTOM) {
    // Older records owned the entire snapshot. New records only own the fields
    // the reader actually changed, so unrelated global defaults still apply.
    data.readerSettingsOverrideMask =
        version < PRE_IMAGE_GRAYSCALE_READER_SETTINGS_FILE_VERSION
            ? ALL_READER_SETTING_OVERRIDES &
                  ~(IMAGE_GRAYSCALE_OVERRIDE | CHARACTER_SPACING_OVERRIDE | PUBLISHER_FONTS_OVERRIDE |
                    TEXT_DARKNESS_OVERRIDE | TWO_TONE_TEXT_AA_OVERRIDE | RULED_LINES_OVERRIDE)
            : overrideMask;
    data.hasCustomReaderSettings = data.readerSettingsOverrideMask != 0;
    applyReaderSettingsOverrides(data.readerSettings, snapshot, data.readerSettingsOverrideMask);
  }
  data.hasSafeModeOverride = (flags & READER_SETTINGS_FLAG_SAFE_MODE) != 0;
  if (flags & READER_SETTINGS_FLAG_RENDER_MODE) {
    data.hasRenderModeOverride = true;
    data.renderMode = normalizeRenderModeRaw(renderMode);
  }
  if (flags & READER_SETTINGS_FLAG_DICTIONARY_FONT) {
    data.dictionarySdFontFamilyName[sizeof(data.dictionarySdFontFamilyName) - 1] = '\0';
    data.hasDictionaryFontOverride = data.dictionarySdFontFamilyName[0] != '\0';
  }
  if (!data.hasDictionaryFontOverride) {
    std::strncpy(data.dictionarySdFontFamilyName, settings.dictionarySdFontFamilyName,
                 sizeof(data.dictionarySdFontFamilyName) - 1);
    data.dictionarySdFontFamilyName[sizeof(data.dictionarySdFontFamilyName) - 1] = '\0';
    data.dictionaryFontPointSize = settings.dictionaryFontPointSize;
  }
  if (wordHoldAction <= CrossPointSettings::WORD_HOLD_ASK) data.wordHoldAction = wordHoldAction;
  if (status) *status = ReadStatus::Loaded;
  return data;
}

bool saveBookReaderSettingsFile(const std::string& cachePath, const BookReaderSettingsData& data) {
  FsFile file;
  if (!Storage.openFileForWrite("ERS", cachePath + READER_SETTINGS_FILE_NAME, file)) {
    LOG_ERR("ERS", "Could not open reader settings file for write");
    return false;
  }

  uint8_t flags = 0;
  if (data.readerSettingsOverrideMask != 0) flags |= READER_SETTINGS_FLAG_CUSTOM;
  if (data.hasSafeModeOverride) flags |= READER_SETTINGS_FLAG_SAFE_MODE;
  if (data.hasAutoPageTurnInterval) flags |= READER_SETTINGS_FLAG_AUTO_PAGE_TURN;
  if (data.hasRenderModeOverride) flags |= READER_SETTINGS_FLAG_RENDER_MODE;
  if (data.hasDictionaryFontOverride && data.dictionarySdFontFamilyName[0] != '\0') {
    flags |= READER_SETTINGS_FLAG_DICTIONARY_FONT;
  }
  const uint16_t clampedSeconds = clampAutoPageTurnIntervalSeconds(data.autoPageTurnSeconds);
  ReaderSettingsSnapshot normalizedReaderSettings = data.readerSettings;
  normalizedReaderSettings.epubRenderMode = normalizeRenderModeRaw(data.renderMode);
  // Keep version 16 readable by older firmware when the book has no long-press override.
  const bool hasWordHoldOverride = data.wordHoldAction <= CrossPointSettings::WORD_HOLD_ASK;
  const uint8_t version =
      hasWordHoldOverride ? READER_SETTINGS_FILE_VERSION : PRE_WORD_HOLD_ACTION_READER_SETTINGS_FILE_VERSION;
  const bool ok =
      writeU8(file, version) && writeU8(file, flags) && writeU16(file, clampedSeconds) &&
      writeU8(file, normalizeRenderModeRaw(data.renderMode)) &&
      writeReaderSettingsSnapshot(file, normalizedReaderSettings) &&
      writeExact(file, data.dictionarySdFontFamilyName, sizeof(data.dictionarySdFontFamilyName)) &&
      writeU8(file, data.dictionaryFontPointSize) &&
      writeU32(file, data.readerSettingsOverrideMask & ALL_READER_SETTING_OVERRIDES) &&
      writeU8(file, normalizedReaderSettings.imageGrayscale ? 1 : 0) &&
      writeU8(file, std::min<uint8_t>(normalizedReaderSettings.characterSpacing,
                                      CrossPointSettings::MAX_CHARACTER_SPACING)) &&
      writeU8(file, normalizedReaderSettings.publisherFonts) &&
      writeU8(file, normalizedReaderSettings.textDarkness <= 2 ? normalizedReaderSettings.textDarkness : 0) &&
      writeU8(file, normalizedReaderSettings.twoToneTextAA != 0) &&
      writeU8(file, normalizedReaderSettings.ruledLines <= 3 ? normalizedReaderSettings.ruledLines : 0) &&
      (!hasWordHoldOverride || writeU8(file, data.wordHoldAction));
  file.close();
  if (!ok) {
    LOG_ERR("ERS", "Short write saving reader settings");
  }
  return ok;
}

bool saveBookRenderModeForCache(const CrossPointSettings& settings, const std::string& cachePath,
                                const uint8_t renderMode) {
  BookReaderSettingsData data = loadBookReaderSettingsFile(settings, cachePath);
  data.hasRenderModeOverride = true;
  data.renderMode = normalizeRenderModeRaw(renderMode);
  data.readerSettings.epubRenderMode = data.renderMode;
  return saveBookReaderSettingsFile(cachePath, data);
}

bool saveSafeModeReaderSettingsForCache(const CrossPointSettings& settings, const std::string& cachePath) {
  BookReaderSettingsData data = loadBookReaderSettingsFile(settings, cachePath);
  // Safe Mode only owns its reduced layout features. Keep every other field's
  // existing override mask so inherited fonts and margins can still change.
  data.hasSafeModeOverride = true;
  data.hasRenderModeOverride = true;
  data.renderMode = normalizeRenderModeRaw(settings.epubRenderMode);
  return saveBookReaderSettingsFile(cachePath, data);
}
}  // namespace BookReaderSettingsFile
