#pragma once

#include "CatalogDownloadActivity.h"

// Lists the interface languages that are not built in, downloads the chosen one and makes it the
// reader's language: leaving the screen restarts the reader, which then loads it (LanguagePacks).
class LanguageDownloadActivity final : public CatalogDownloadActivity {
 public:
  LanguageDownloadActivity(GfxRenderer& renderer, MappedInputManager& input);

 private:
  std::string folder() override;
  Installed installed(const std::string& root, const DownloadCatalog::Edition& edition) override;
  StrId place(const std::string& archive, const std::string& root, const DownloadCatalog::Edition& edition) override;
  void discard(const std::string&, const DownloadCatalog::Edition&) override {}
};
