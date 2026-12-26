// A downloaded language (scripts/build_languages.py): every text it has, English for the others, and
// nothing changed by a file that is damaged or in a format this firmware does not know.
#include <I18n.h>
#include <I18nStrings.h>

#include <cassert>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {
using Bytes = std::vector<uint8_t>;

template <typename T>
void put(Bytes& bytes, const T value) {
  const auto* raw = reinterpret_cast<const uint8_t*>(&value);
  bytes.insert(bytes.end(), raw, raw + sizeof(value));
}

// Two texts of this version around one that another version words differently.
Bytes smallPack(const uint32_t version = 1, const uint16_t lastOffset = 6) {
  uint32_t first = TEXT_IDS[static_cast<size_t>(StrId::STR_SETTINGS_TITLE)];
  uint32_t second = TEXT_IDS[static_cast<size_t>(StrId::STR_BROWSE_FILES)];
  std::string texts("Eins\0Zwei\0Alt\0", 14);
  if (first > second) std::swap(first, second);
  Bytes body;
  put(body, first);
  put(body, first + 1);
  put(body, second);
  put(body, uint16_t{0});
  put(body, uint16_t{10});
  put(body, lastOffset);
  body.insert(body.end(), texts.begin(), texts.end());
  uint32_t hash = 0x811C9DC5u;
  for (const uint8_t byte : body) hash = (hash ^ byte) * 0x01000193u;
  Bytes pack{'O', 'R', 'B', 'I', 'L', 'A', 'N', 'G'};
  put(pack, version);
  put(pack, uint32_t{3});
  put(pack, static_cast<uint32_t>(texts.size()));
  put(pack, hash);
  pack.insert(pack.end(), body.begin(), body.end());
  return pack;
}
}  // namespace

int main(int argc, char** argv) {
  assert(argc == 2);
  std::ifstream file(argv[1], std::ios::binary);
  const Bytes german((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  assert(german.size() > 1000 && german.size() <= I18n::MAX_PACK_BYTES);

  Bytes damaged = german;
  damaged[damaged.size() / 2] ^= 1;
  assert(!I18N.usePack(Language::DE, damaged.data(), damaged.size()));
  for (const size_t size : {size_t{0}, size_t{10}, size_t{24}, german.size() - 1})
    assert(!I18N.usePack(Language::DE, german.data(), size));
  const Bytes later = smallPack(2);
  assert(!I18N.usePack(Language::DE, later.data(), later.size()));
  assert(std::strcmp(I18N.getCode(), "EN") == 0 && std::strcmp(tr(STR_SETTINGS_TITLE), "Settings") == 0);

  assert(I18N.usePack(Language::DE, german.data(), german.size()));
  assert(std::strcmp(I18N.getCode(), "DE") == 0);
  assert(std::strcmp(tr(STR_SETTINGS_TITLE), "Einstellungen") == 0);
  assert(I18N.hasTranslation(StrId::STR_SETTINGS_TITLE));
  assert(!I18N.hasTranslation(StrId::STR_ORBITINK) && std::strcmp(tr(STR_ORBITINK), "OrbitInk") == 0);
  assert(!I18N.isSingular(0));
  {
    I18n::ScopedLanguage french(Language::FR);
    assert(std::strcmp(tr(STR_SETTINGS_TITLE), "Réglages") == 0);
  }
  assert(std::strcmp(tr(STR_SETTINGS_TITLE), "Einstellungen") == 0);

  const Bytes small = smallPack(1, 5);
  assert(I18N.usePack(Language::PT, small.data(), small.size()));
  const std::string both = std::string(tr(STR_SETTINGS_TITLE)) + tr(STR_BROWSE_FILES);
  assert(both == "EinsZwei" || both == "ZweiEins");
  assert(!I18N.hasTranslation(StrId::STR_MENU) && std::strcmp(tr(STR_MENU), "Menu") == 0);
  assert(I18N.isSingular(0) && I18N.isSingular(1));

  // An offset past the texts is not followed.
  const Bytes outside = smallPack(1, 14);
  assert(I18N.usePack(Language::PT, outside.data(), outside.size()));
  assert(I18N.hasTranslation(StrId::STR_SETTINGS_TITLE) != I18N.hasTranslation(StrId::STR_BROWSE_FILES));
  return 0;
}
