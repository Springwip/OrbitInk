#pragma once

#include <I18nKeys.h>

#include <cstddef>
#include <cstdint>

// Bump RELEASE_NOTES_REVISION whenever the notes table below changes for a new release.
// Everyone whose saved revision is lower (including fresh installs) sees What's New once.
// Revision 1 held CrossInk 2.0.0's notes; 2 is OrbitInk Next's first set.
constexpr uint16_t RELEASE_NOTES_REVISION = 2;
// The header shows the installed OrbitInk version (AppVersion::version()), which these notes
// describe: CROSSINK_VERSION reaches BuildInfo.cpp only, so a version bump rebuilds one file.
// This repository's releases page, where over-the-air updates come from. It is private:
// the page opens for accounts with access to the repository.
constexpr char RELEASE_NOTES_CHANGELOG_URL[] = "github.com/Springwip/OrbitInk/releases";

constexpr size_t RELEASE_NOTES_MAX_PATH = 5;

struct ReleaseNoteItem {
  StrId title;
  StrId body;           // StrId::_COUNT when the item has no body text
  const StrId* path;    // Menu path shown as a boxed label; nullptr when absent
  uint8_t pathLength;   // Number of StrIds in path
  const char* literal;  // Optional untranslated line (for example a URL)
  uint8_t devices;      // ReleaseNoteDevice bits: which readers' builds show the item
};

// Each firmware image is built for one reader, so an item meant for the other one is skipped.
enum ReleaseNoteDevice : uint8_t {
  RELEASE_NOTE_EEGO_A4 = 1 << 0,
  RELEASE_NOTE_METALIO_4PLUS = 1 << 1,
  RELEASE_NOTE_ALL_DEVICES = RELEASE_NOTE_EEGO_A4 | RELEASE_NOTE_METALIO_4PLUS,
};

// The ReleaseNoteDevice bit of the reader this image is built for.
uint8_t releaseNotesThisDevice();
inline bool releaseNoteShown(const ReleaseNoteItem& item) { return (item.devices & releaseNotesThisDevice()) != 0; }

extern const ReleaseNoteItem RELEASE_NOTES[];
extern const size_t RELEASE_NOTES_COUNT;

// True when at least one string in the current notes is missing from the active UI language.
// Translations identical to English are stored as missing, so every note string must read
// differently from English in each language, or that language is always offered Update.
bool releaseNotesNeedLanguageUpdate();
// True when What's New should offer a one-click download of the saved UI language: it is a downloadable
// non-English language, and it is either not the active language (for example after upgrading from firmware
// with built-in translations) or its pack lacks the current notes. updateTried guards against offering it forever.
bool releaseNotesOfferLanguageUpdate(const char* preferredCode, const char* activeCode, uint16_t updateTried);
