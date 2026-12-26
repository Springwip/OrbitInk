#include "I18n.h"

#include <I18nStrings.h>
#include <Logging.h>

#include <cstring>
#include <new>
#include <utility>

namespace {
constexpr size_t KEY_COUNT = static_cast<size_t>(StrId::_COUNT);
const char* english(uint16_t id) { return i18n_strings::STRINGS_EN_DATA + i18n_strings::OFFSETS_EN[id]; }

// A downloaded language, little-endian: header, then the ids in increasing order, the offset of
// each text, and the texts, each ended by a zero.
struct PackHeader {
  char magic[8];
  uint32_t version;
  uint32_t count;
  uint32_t textBytes;
  uint32_t hash;  // FNV-1a of all that follows
};
static_assert(sizeof(PackHeader) == 24);
constexpr char PACK_MAGIC[8] = {'O', 'R', 'B', 'I', 'L', 'A', 'N', 'G'};
constexpr uint32_t PACK_VERSION = 1;

uint32_t fnv1a(const uint8_t* data, const size_t size) {
  uint32_t hash = 0x811C9DC5u;
  for (size_t i = 0; i < size; ++i) hash = (hash ^ data[i]) * 0x01000193u;
  return hash;
}

// Per task, so a web handler's language never leaks into the render task's text.
thread_local const LangStrings* taskLanguage = nullptr;
thread_local int taskLanguageId = -1;  // the pinned Language, -1 without a ScopedLanguage
const char* lookup(const LangStrings& strings, size_t index) {
  const uint16_t offset = strings.offsets[index];
  // Reserve one offset for English fallback; localized blobs may use the other 16 bits.
  return offset == I18N_ENGLISH_FALLBACK_OFFSET ? english(static_cast<uint16_t>(index)) : strings.data + offset;
}
}  // namespace

I18n::I18n() { selectBuiltin(Language::EN); }
I18n::ScopedLanguage::ScopedLanguage(Language language)
    : previous_(taskLanguage),
      previousLanguage_(taskLanguageId),
      strings_(getLanguageStrings(isLanguageBuiltIn(language) ? language : Language::EN)) {
  taskLanguage = &strings_;
  taskLanguageId = static_cast<int>(isLanguageBuiltIn(language) ? language : Language::EN);
}
I18n::ScopedLanguage::~ScopedLanguage() {
  taskLanguage = previous_;
  taskLanguageId = previousLanguage_;
}
void I18n::selectBuiltin(Language language) {
  if (!isLanguageBuiltIn(language)) language = Language::EN;
  language_ = language;
  strings_ = getLanguageStrings(language);
}
I18n& I18n::getInstance() {
  static I18n instance;
  return instance;
}
const char* I18n::get(StrId id) const {
  const size_t index = static_cast<size_t>(id);
  if (index >= KEY_COUNT) return "???";
  return lookup(taskLanguage ? *taskLanguage : strings_, index);
}
bool I18n::isSingular(const long count) const {
  // The language tr() answers in on this task: a ScopedLanguage's, else the device's.
  const Language active = taskLanguageId >= 0 ? static_cast<Language>(taskLanguageId) : language_;
  if (active == Language::FR || active == Language::PT) return count == 0 || count == 1;
  return count == 1;
}

bool I18n::hasTranslation(StrId id) const {
  const size_t index = static_cast<size_t>(id);
  if (index >= KEY_COUNT) return false;
  if (language_ == Language::EN) return true;
  return strings_.offsets[index] != I18N_ENGLISH_FALLBACK_OFFSET;
}
void I18n::begin(const char* preferredCode) {
  if (begun_) return;
  begun_ = true;
  if (!preferredCode || std::strcmp(preferredCode, "EN") == 0) return;
  selectBuiltin(languageFromCode(preferredCode));
  if (std::strcmp(getCode(), preferredCode) != 0)
    LOG_ERR("LANG", "Interface language %s is not built in; using %s", preferredCode, getName());
  else
    LOG_INF("LANG", "Interface language %s", getCode());
}
bool I18n::usePack(const Language language, const uint8_t* pack, const size_t size) {
  PackHeader header;
  if (size < sizeof(header)) return false;
  std::memcpy(&header, pack, sizeof(header));
  const uint8_t* body = pack + sizeof(header);
  const size_t bodySize = size - sizeof(header);
  constexpr size_t ENTRY = sizeof(uint32_t) + sizeof(uint16_t);
  if (std::memcmp(header.magic, PACK_MAGIC, sizeof(PACK_MAGIC)) != 0 || header.version != PACK_VERSION ||
      header.textBytes == 0 || header.textBytes > I18N_ENGLISH_FALLBACK_OFFSET || header.count > bodySize / ENTRY ||
      bodySize - header.count * ENTRY != header.textBytes || body[bodySize - 1] != 0 ||
      fnv1a(body, bodySize) != header.hash) {
    LOG_ERR("LANG", "Damaged or unknown language file (%zu bytes)", size);
    return false;
  }
  std::unique_ptr<uint16_t[]> offsets(new (std::nothrow) uint16_t[KEY_COUNT]);
  if (!offsets) return false;
  const auto idAt = [body](const size_t i) {
    uint32_t id;
    std::memcpy(&id, body + i * sizeof(id), sizeof(id));
    return id;
  };
  size_t found = 0;
  for (size_t key = 0; key < KEY_COUNT; ++key) {
    const uint32_t wanted = TEXT_IDS[key];
    size_t low = 0, high = header.count;
    while (low < high) {
      const size_t middle = (low + high) / 2;
      if (idAt(middle) < wanted)
        low = middle + 1;
      else
        high = middle;
    }
    offsets[key] = I18N_ENGLISH_FALLBACK_OFFSET;
    if (low == header.count || idAt(low) != wanted) continue;
    uint16_t offset;
    std::memcpy(&offset, body + header.count * sizeof(uint32_t) + low * sizeof(offset), sizeof(offset));
    if (offset >= header.textBytes) continue;
    offsets[key] = offset;
    ++found;
  }
  LOG_INF("LANG", "%s: %zu of %zu texts, the others in English", LANGUAGE_CODES[static_cast<uint8_t>(language)], found,
          KEY_COUNT);
  begun_ = true;
  language_ = language;
  packOffsets_ = std::move(offsets);
  strings_ = {reinterpret_cast<const char*>(body + header.count * ENTRY), packOffsets_.get()};
  return true;
}
const char* I18n::getCode() const { return LANGUAGE_CODES[static_cast<uint8_t>(language_)]; }
const char* I18n::getName() const { return LANGUAGE_NAMES[static_cast<uint8_t>(language_)]; }
bool I18n::isRightToLeft() const {
  return language_ == Language::HE || language_ == Language::AR || language_ == Language::FA;
}
const char* I18n::getLanguageName(Language lang) const {
  const size_t index = static_cast<size_t>(lang);
  return index < getLanguageCount() ? LANGUAGE_NAMES[index] : "???";
}
Language I18n::languageFromCode(const char* code) {
  if (code)
    for (uint8_t i = 0; i < getLanguageCount(); ++i)
      if (std::strcmp(code, LANGUAGE_CODES[i]) == 0) return static_cast<Language>(i);
  return Language::EN;
}
const char* I18n::getCharacterSet(Language language) {
  const auto index = static_cast<uint8_t>(language);
  return CHARACTER_SETS[index < getLanguageCount() ? index : 0];
}
