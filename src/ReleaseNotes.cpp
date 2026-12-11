#include "ReleaseNotes.h"

#include <I18n.h>

#include <cstring>

#include "AppCapabilities.h"

namespace {
constexpr StrId DIAGNOSTICS_PATH[] = {StrId::STR_SETTINGS_TITLE, StrId::STR_CAT_SYSTEM, StrId::STR_DIAGNOSTICS};
constexpr StrId SYNC_HISTORY_PATH[] = {StrId::STR_SETTINGS_TITLE, StrId::STR_CAT_SYSTEM, StrId::STR_DIAGNOSTICS,
                                       StrId::STR_SYNC_HISTORY};
constexpr StrId BACKUPS_PATH[] = {StrId::STR_SETTINGS_TITLE, StrId::STR_CAT_SYSTEM, StrId::STR_SETTINGS_BACKUPS};
constexpr StrId ORPHAN_PATH[] = {StrId::STR_SETTINGS_TITLE, StrId::STR_CAT_SYSTEM, StrId::STR_SYSTEM_FILES_CACHE,
                                 StrId::STR_ORPHAN_CACHES};
static_assert(sizeof(SYNC_HISTORY_PATH) / sizeof(StrId) <= RELEASE_NOTES_MAX_PATH);
static_assert(sizeof(ORPHAN_PATH) / sizeof(StrId) <= RELEASE_NOTES_MAX_PATH);

constexpr bool sameText(const char* a, const char* b) { return *a == *b && (*a == '\0' || sameText(a + 1, b + 1)); }

#ifdef CROSSINK_FIRMWARE_DEVICE_TYPE
constexpr uint8_t THIS_DEVICE =
    sameText(CROSSINK_FIRMWARE_DEVICE_TYPE, "metalio_eink4plus") ? RELEASE_NOTE_METALIO_4PLUS : RELEASE_NOTE_EEGO_A4;
#else
constexpr uint8_t THIS_DEVICE = RELEASE_NOTE_EEGO_A4;
#endif

#define NOTE_PATH(path) path, sizeof(path) / sizeof(StrId)
}  // namespace

const ReleaseNoteItem RELEASE_NOTES[] = {
    {StrId::STR_NOTES_DIAGNOSTICS_TITLE, StrId::STR_NOTES_DIAGNOSTICS_BODY, NOTE_PATH(DIAGNOSTICS_PATH), nullptr,
     RELEASE_NOTE_ALL_DEVICES},
    {StrId::STR_NOTES_CONTINUITY_TITLE, StrId::STR_NOTES_CONTINUITY_BODY, NOTE_PATH(SYNC_HISTORY_PATH), nullptr,
     RELEASE_NOTE_ALL_DEVICES},
    {StrId::STR_NOTES_HOME_TITLE, StrId::STR_NOTES_HOME_BODY, nullptr, 0, nullptr, RELEASE_NOTE_ALL_DEVICES},
    {StrId::STR_NOTES_READING_TITLE, StrId::STR_NOTES_READING_BODY, nullptr, 0, nullptr, RELEASE_NOTE_ALL_DEVICES},
    {StrId::STR_NOTES_UPDATES_TITLE, StrId::STR_NOTES_UPDATES_BODY, NOTE_PATH(BACKUPS_PATH), nullptr,
     RELEASE_NOTE_ALL_DEVICES},
    {StrId::STR_NOTES_SPACE_TITLE, StrId::STR_NOTES_SPACE_BODY, NOTE_PATH(ORPHAN_PATH), nullptr,
     RELEASE_NOTE_ALL_DEVICES},
    {StrId::STR_NOTES_A4_VCOM_TITLE, StrId::STR_NOTES_A4_VCOM_BODY, NOTE_PATH(DIAGNOSTICS_PATH), nullptr,
     RELEASE_NOTE_EEGO_A4},
    {StrId::STR_NOTES_METALIO_TITLE, StrId::STR_NOTES_METALIO_BODY, nullptr, 0, nullptr, RELEASE_NOTE_METALIO_4PLUS},
    {StrId::STR_RELEASE_NOTES_FULL_CHANGELOG, StrId::_COUNT, nullptr, 0, RELEASE_NOTES_CHANGELOG_URL,
     RELEASE_NOTE_ALL_DEVICES},
};
#undef NOTE_PATH
const size_t RELEASE_NOTES_COUNT = sizeof(RELEASE_NOTES) / sizeof(RELEASE_NOTES[0]);

uint8_t releaseNotesThisDevice() { return THIS_DEVICE; }

bool releaseNotesNeedLanguageUpdate() {
  for (size_t i = 0; i < RELEASE_NOTES_COUNT; ++i) {
    const ReleaseNoteItem& item = RELEASE_NOTES[i];
    if (!releaseNoteShown(item)) continue;
    if (!I18N.hasTranslation(item.title)) return true;
    if (item.body != StrId::_COUNT && !I18N.hasTranslation(item.body)) return true;
  }
  return false;
}

bool releaseNotesOfferLanguageUpdate(const char* preferredCode, const char* activeCode, const uint16_t updateTried) {
  if (!ORBITINK_APP_CAP_LANGUAGE_DOWNLOADS) return false;  // No language catalog to download from.
  if (!preferredCode || !activeCode || updateTried >= RELEASE_NOTES_REVISION) return false;
  if (!std::strcmp(preferredCode, "EN") || !I18n::supportedDownload(preferredCode)) return false;
  return std::strcmp(preferredCode, activeCode) != 0 || releaseNotesNeedLanguageUpdate();
}
