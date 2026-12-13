// OrbitInk firmware configuration (ORBITINK_SD_UI_LANGUAGES = 0): interface languages come
// only from the firmware. A YAML file on the SD card is never listed or installed, a saved
// code that is not built in (an install from an earlier firmware) starts in English, and the
// French built into the firmware still works.
#include <I18n.h>
#include <I18nStrings.h>

#include <cassert>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

static_assert(ORBITINK_SD_UI_LANGUAGES == 0, "this test checks the firmware configuration");

int main(int argc, char** argv) {
  assert(argc == 3);
  // One folder per test case: ctest runs the three cases in parallel.
  const std::filesystem::path sd =
      std::filesystem::temp_directory_path() / (std::string("orbitink-builtin-only-sd-") + argv[1] + "-" + argv[2]);
  std::filesystem::remove_all(sd);
  std::filesystem::create_directories(sd / ".crossink/languages");
  std::ofstream(sd / ".crossink/languages/de.yaml") << "_language_name: \"Deutsch\"\n_language_code: \"DE\"\n";
  setenv("CROSSINK_TEST_SD", sd.c_str(), 1);

  I18N.begin(argv[1], 7);
  assert(std::strcmp(I18N.getCode(), argv[2]) == 0);
  assert(I18N.getGeneration() == 0);
  const std::string settings = tr(STR_SETTINGS_TITLE);
  assert(settings == (std::strcmp(argv[2], "FR") == 0 ? "Réglages" : "Settings"));

  I18n::Catalog catalog;
  assert(I18N.discover(catalog) == language_cache::Result::Ok);
  assert(catalog.count == 2);
  assert(std::strcmp(catalog.code(0), "EN") == 0 && !*catalog.file(0));
  assert(std::strcmp(catalog.code(1), "FR") == 0 && !*catalog.file(1));
  I18n::Option option;
  catalog.select(1, option);
  assert(std::strcmp(option.code, "FR") == 0 && option.path[0] == '\0' && option.generation == 0);

  language_cache::Metadata metadata;
  const I18n::SourceProjection projection{"/.crossink/languages/de.yaml", &metadata};
  assert(I18N.discover(catalog, nullptr, nullptr, &projection) == language_cache::Result::Invalid);
  language_cache::Installed installed;
  assert(I18N.prepare("/.crossink/languages/de.yaml", installed) == language_cache::Result::StorageUnavailable);
  assert(I18N.validateSource("/.crossink/languages/de.yaml", "DE", I18n::sourceContract(), I18n::keysetContract()) ==
         language_cache::Result::Invalid);
  assert(!I18n::supportedDownload("DE") && !I18n::supportedDownload("FR"));
  assert(std::strcmp(I18N.getCode(), argv[2]) == 0);  // nothing above changed the language
  std::filesystem::remove_all(sd);
  return 0;
}
