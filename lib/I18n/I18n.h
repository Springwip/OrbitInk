#pragma once

#include <I18nKeys.h>

#include <cstdint>

// Interface languages are built into the firmware (English and French in OrbitInk). A
// language code saved by an earlier firmware that installed a language from the SD card
// starts in English; the flash slots such a firmware wrote are left untouched.
class I18n {
 public:
  static I18n& getInstance();
  I18n(const I18n&) = delete;
  I18n& operator=(const I18n&) = delete;

  const char* get(StrId id) const;
  // Pins the calling task's tr() to one built-in language while the guard lives, without
  // touching the device language: the web portal answers in the language its page asked for
  // while the reader keeps drawing in its own.
  class ScopedLanguage {
   public:
    explicit ScopedLanguage(Language language);
    ~ScopedLanguage();
    ScopedLanguage(const ScopedLanguage&) = delete;
    ScopedLanguage& operator=(const ScopedLanguage&) = delete;

   private:
    const LangStrings* previous_;
    int previousLanguage_;
    LangStrings strings_;
  };
  const char* operator[](StrId id) const { return get(id); }
  // True when the active language has its own text for id (English always does).
  bool hasTranslation(StrId id) const;
  // Whether a count takes the singular noun: French puts 0 and 1 in the singular, English
  // only 1 ("0 livre", "0 books"). A negative count (unknown, shown as "-") is plural.
  bool isSingular(long count) const;
  // Called once before activities/rendering start.
  void begin(const char* preferredCode);
  Language getLanguage() const { return language_; }
  const char* getCode() const;
  const char* getName() const;
  bool isRightToLeft() const;
  const char* getLanguageName(Language lang) const;
  static Language languageFromCode(const char* code);
  static const char* getCharacterSet(Language lang);

 private:
  I18n();
  void selectBuiltin(Language language);
  LangStrings builtin_;
  Language language_ = Language::EN;
  bool begun_ = false;
};

#define tr(id) I18n::getInstance().get(StrId::id)
#define I18N I18n::getInstance()
