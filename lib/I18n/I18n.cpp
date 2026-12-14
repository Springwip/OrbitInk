#include "I18n.h"

#include <I18nStrings.h>
#include <Logging.h>

#include <cstring>

namespace {
constexpr size_t KEY_COUNT = static_cast<size_t>(StrId::_COUNT);
const char* english(uint16_t id) { return i18n_strings::STRINGS_EN_DATA + i18n_strings::OFFSETS_EN[id]; }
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
  builtin_ = getLanguageStrings(language);
}
I18n& I18n::getInstance() {
  static I18n instance;
  return instance;
}
const char* I18n::get(StrId id) const {
  const size_t index = static_cast<size_t>(id);
  if (index >= KEY_COUNT) return "???";
  return lookup(taskLanguage ? *taskLanguage : builtin_, index);
}
bool I18n::isSingular(const long count) const {
  // The language tr() answers in on this task: a ScopedLanguage's, else the device's.
  const Language active = taskLanguageId >= 0 ? static_cast<Language>(taskLanguageId) : language_;
  if (active == Language::FR) return count >= -1 && count <= 1;
  return count == 1 || count == -1;
}

bool I18n::hasTranslation(StrId id) const {
  const size_t index = static_cast<size_t>(id);
  if (index >= KEY_COUNT) return false;
  if (language_ == Language::EN) return true;
  return builtin_.offsets[index] != I18N_ENGLISH_FALLBACK_OFFSET;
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
