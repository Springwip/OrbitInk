#include "ReleaseNotes.h"

#include <I18n.h>

#include <cstring>

namespace {
constexpr bool sameText(const char* a, const char* b) { return *a == *b && (*a == '\0' || sameText(a + 1, b + 1)); }

#ifdef CROSSINK_FIRMWARE_DEVICE_TYPE
constexpr uint8_t THIS_DEVICE =
    sameText(CROSSINK_FIRMWARE_DEVICE_TYPE, "metalio_eink4plus") ? RELEASE_NOTE_METALIO_4PLUS : RELEASE_NOTE_EEGO_A4;
#else
constexpr uint8_t THIS_DEVICE = RELEASE_NOTE_EEGO_A4;
#endif
}  // namespace

// What's New for 0.1.0-beta.2: what changed since beta.1, in line with its release notes.
const ReleaseNoteItem RELEASE_NOTES[] = {
    {StrId::STR_NOTES_LIBRARY_TITLE, StrId::STR_NOTES_LIBRARY_BODY, nullptr, 0, nullptr, RELEASE_NOTE_ALL_DEVICES},
    {StrId::STR_NOTES_LOOK_TITLE, StrId::STR_NOTES_LOOK_BODY, nullptr, 0, nullptr, RELEASE_NOTE_ALL_DEVICES},
    {StrId::STR_NOTES_STATS_TITLE, StrId::STR_NOTES_STATS_BODY, nullptr, 0, nullptr, RELEASE_NOTE_ALL_DEVICES},
    {StrId::STR_NOTES_SYNC_TITLE, StrId::STR_NOTES_SYNC_BODY, nullptr, 0, nullptr, RELEASE_NOTE_ALL_DEVICES},
    {StrId::STR_NOTES_FIXES_TITLE, StrId::STR_NOTES_FIXES_BODY, nullptr, 0, nullptr, RELEASE_NOTE_ALL_DEVICES},
    {StrId::STR_NOTES_METALIO_TITLE, StrId::STR_NOTES_METALIO_BODY, nullptr, 0, nullptr, RELEASE_NOTE_METALIO_4PLUS},
    {StrId::STR_RELEASE_NOTES_FULL_CHANGELOG, StrId::_COUNT, nullptr, 0, RELEASE_NOTES_CHANGELOG_URL,
     RELEASE_NOTE_ALL_DEVICES},
};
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
