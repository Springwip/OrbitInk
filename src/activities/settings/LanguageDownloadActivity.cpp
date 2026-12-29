#include "LanguageDownloadActivity.h"

#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

#include "CrossPointSettings.h"
#include "util/LanguagePacks.h"

#ifndef LANGUAGE_DOWNLOAD_BASE_URL
#define LANGUAGE_DOWNLOAD_BASE_URL "https://springwip.github.io/OrbitInk-Assets/languages/"
#endif

namespace {
using DownloadCatalog::Edition;

// A file is named after its language code: "pt2" holds PT2. English when this firmware does not know it.
Language languageOf(const Edition& edition) {
  std::string code = edition.name;
  std::transform(code.begin(), code.end(), code.begin(),
                 [](const unsigned char c) { return static_cast<char>(std::toupper(c)); });
  return I18n::languageFromCode(code.c_str());
}
}  // namespace

LanguageDownloadActivity::LanguageDownloadActivity(GfxRenderer& renderer, MappedInputManager& input)
    : CatalogDownloadActivity("LanguageDownload", renderer, input,
                              {StrId::STR_LANGUAGE, StrId::STR_DOWNLOAD_LANGUAGE, "languages", LanguagePacks::EXTENSION,
                               LANGUAGE_DOWNLOAD_BASE_URL, "ORBITINK_SIM_LANGUAGE_BASE_URL"}) {}

std::string LanguageDownloadActivity::folder() { return LanguagePacks::FOLDER; }

CatalogDownloadActivity::Installed LanguageDownloadActivity::installed(const std::string&, const Edition& edition) {
  const std::string path = LanguagePacks::path(languageOf(edition));
  if (!Storage.exists(path.c_str())) return Installed::No;
  return replacedSince(path + ".sha256", edition) ? Installed::Older : Installed::Yes;
}

StrId LanguageDownloadActivity::place(const std::string& archive, const std::string&, const Edition& edition) {
  const Language language = languageOf(edition);
  if (isLanguageBuiltIn(language)) {
    LOG_ERR("LANG", "%s is not a language to download", edition.name.c_str());
    return StrId::STR_UPDATE_HASH_MISMATCH;
  }
  const std::string path = LanguagePacks::path(language);
  if (Storage.exists(path.c_str()) && !Storage.remove(path.c_str())) return StrId::STR_LANGUAGE_IO_ERROR;
  if (!Storage.rename(archive.c_str(), path.c_str())) return StrId::STR_LANGUAGE_IO_ERROR;
  // Only used to offer an update: the language is complete without it.
  if (!Storage.writeFile((path + ".sha256").c_str(), edition.sha256.c_str())) {
    LOG_ERR("LANG", "Cannot keep the digest of %s", edition.name.c_str());
  }
  char previousCode[sizeof(SETTINGS.languageCode)];
  std::strcpy(previousCode, SETTINGS.languageCode);
  std::snprintf(SETTINGS.languageCode, sizeof(SETTINGS.languageCode), "%s",
                LANGUAGE_CODES[static_cast<uint8_t>(language)]);
  if (SETTINGS.saveToFile()) return StrId::STR_OK;
  std::strcpy(SETTINGS.languageCode, previousCode);
  return StrId::STR_LANGUAGE_SAVE_FAILED;
}
