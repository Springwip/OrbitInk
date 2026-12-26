#pragma once

#include <I18n.h>

#include <string>

// Interface languages downloaded to the SD card (LanguageDownloadActivity). The one in use is read
// into PSRAM once, at boot. A text the file does not have shows in English (I18n::usePack).
namespace LanguagePacks {
extern const char* const FOLDER;
extern const char* const EXTENSION;

std::string path(Language language);
// Starts the interface in the saved language: built in, or downloaded. Anything else is English.
void begin(const char* code);
}  // namespace LanguagePacks
