// The web portal answers each request in the page's language (its orbitink_lang cookie)
// without touching the device language: I18n::ScopedLanguage overrides tr() for the
// current task (thread) only and restores the previous language when it ends.
#include <I18n.h>
#include <I18nStrings.h>

#include <cassert>
#include <cstring>
#include <string>
#include <thread>

int main() {
  I18N.begin("EN", 0);
  const std::string english = tr(STR_SETTINGS_TITLE);
  assert(english == "Settings");
  {
    I18n::ScopedLanguage french(Language::FR);
    const std::string translated = tr(STR_SETTINGS_TITLE);
    assert(translated != english);
    assert(translated == "Réglages");

    std::string other;
    std::thread([&other] { other = tr(STR_SETTINGS_TITLE); }).join();
    assert(other == english);  // other tasks keep the device language

    {
      I18n::ScopedLanguage nested(Language::EN);
      assert(english == tr(STR_SETTINGS_TITLE));
    }
    assert(translated == tr(STR_SETTINGS_TITLE));    // nesting restores the outer scope
    assert(std::strcmp(I18N.getCode(), "EN") == 0);  // device language untouched
  }
  assert(english == tr(STR_SETTINGS_TITLE));
  return 0;
}
