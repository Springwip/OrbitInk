#include "LanguagePacks.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <StoragePaths.h>

#include <algorithm>
#include <cctype>

namespace LanguagePacks {
const char* const FOLDER = ORBITINK_DATA_DIR "/languages";
const char* const EXTENSION = ".lang";

std::string path(const Language language) {
  std::string name = LANGUAGE_CODES[static_cast<uint8_t>(language)];
  std::transform(name.begin(), name.end(), name.begin(),
                 [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return std::string(FOLDER) + "/" + name + EXTENSION;
}

namespace {
bool load(const Language language) {
  HalFile file;
  const std::string source = path(language);
  if (!Storage.exists(source.c_str()) || !Storage.openFileForRead("LANG", source, file)) return false;
  const size_t size = file.size();
  if (size == 0 || size > I18n::MAX_PACK_BYTES) return false;
  auto pack = makePsramByteBufferNoThrow(size);
  if (!pack) pack = makeHeapByteBufferNoThrow(size);
  if (!pack || file.read(pack.get(), size) != static_cast<int>(size)) return false;
  if (!I18N.usePack(language, pack.get(), size)) return false;
  // The interface points into it until the next restart.
  (void)pack.release();
  return true;
}
}  // namespace

void begin(const char* code) {
  const Language language = I18n::languageFromCode(code);
  if (!isLanguageBuiltIn(language) && load(language)) {
    LOG_INF("LANG", "Interface language %s, from the card", I18N.getCode());
    return;
  }
  I18N.begin(code);
}
}  // namespace LanguagePacks
