#pragma once

#include "CatalogDownloadActivity.h"

// Lists OrbitInk's dictionaries, downloads the chosen one, unpacks it into the dictionaries folder
// and selects it.
class DictionaryDownloadActivity final : public CatalogDownloadActivity {
 public:
  DictionaryDownloadActivity(GfxRenderer& renderer, MappedInputManager& input);

 private:
  std::string folder() override;
  Installed installed(const std::string& root, const DownloadCatalog::Edition& edition) override;
  StrId place(const std::string& archive, const std::string& root, const DownloadCatalog::Edition& edition) override;
  void discard(const std::string& root, const DownloadCatalog::Edition& edition) override;
};
