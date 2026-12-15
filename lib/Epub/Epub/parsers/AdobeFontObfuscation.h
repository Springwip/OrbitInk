#pragma once

#include <Print.h>
#include <XmlParserUtils.h>

#include <array>
#include <string>

#include "Sha1.h"

// Reads only the requested font's manifest entry, or the package identifiers the two font
// obfuscation methods need: the first UUID identifier (Adobe) and the SHA-1 of the
// unique identifier (IDPF, EPUB 3). No manifest/resource list is retained in RAM.
class AdobeFontObfuscation : public Print {
 public:
  using Key = std::array<uint8_t, 16>;
  explicit AdobeFontObfuscation(const std::string* fontPath = nullptr) : fontPath_(fontPath) {}
  ~AdobeFontObfuscation() override { destroyXmlParser(parser_); }
  bool setup();
  bool finish();
  bool isAdobeFont() const { return adobeFont_; }
  bool isIdpfFont() const { return idpfFont_; }
  bool hasKey() const { return hasKey_; }
  const Key& key() const { return key_; }
  // IDPF key: SHA-1 of the identifier named by package@unique-identifier, white space
  // removed; the first dc:identifier when that attribute names none.
  bool hasIdpfKey() const { return uniqueHashed_ || firstHashed_; }
  Sha1::Digest idpfKey() const;
  size_t write(uint8_t data) override { return write(&data, 1); }
  size_t write(const uint8_t* data, size_t size) override;

 private:
  XML_Parser parser_ = nullptr;
  const std::string* fontPath_;
  Key key_{};
  char identifier_[46]{};
  size_t identifierLength_ = 0;
  unsigned depth_ = 0;
  bool rootValid_ = false;
  bool metadata_ = false;
  bool identifierActive_ = false;
  bool uuidScheme_ = false;
  bool identifierOverflow_ = false;
  bool hasKey_ = false;
  bool encryptedData_ = false;
  bool cipherData_ = false;
  bool adobeMethod_ = false;
  bool matchingPath_ = false;
  bool adobeFont_ = false;
  bool idpfMethod_ = false;
  bool idpfFont_ = false;
  char uniqueId_[64]{};
  bool hashUnique_ = false;
  bool hashFirst_ = false;
  bool uniqueHashed_ = false;
  bool firstHashed_ = false;
  bool anyIdentifier_ = false;
  Sha1 uniqueHash_;
  Sha1 firstHash_;
  static void XMLCALL start(void* context, const XML_Char* name, const XML_Char** atts);
  static void XMLCALL end(void* context, const XML_Char* name);
  static void XMLCALL text(void* context, const XML_Char* data, int size);
};

// Transform only the prefix, with an offset that survives arbitrary ZIP chunks.
// The input belongs to the ZIP reader and must never be modified in place.
class ObfuscatedFontStream : public Print {
 public:
  // keyLength at most 20; prefix: 1024 bytes for Adobe, 1040 for IDPF.
  ObfuscatedFontStream(Print& output, const uint8_t* key, size_t keyLength, size_t prefix);
  size_t write(uint8_t data) override { return write(&data, 1); }
  size_t write(const uint8_t* data, size_t size) override;

 private:
  Print& output_;
  uint8_t key_[20]{};
  size_t keyLength_;
  size_t prefix_;
  size_t offset_ = 0;
};

class AdobeFontStream : public ObfuscatedFontStream {
 public:
  AdobeFontStream(Print& output, const AdobeFontObfuscation::Key& key)
      : ObfuscatedFontStream(output, key.data(), key.size(), 1024) {}
};

class IdpfFontStream : public ObfuscatedFontStream {
 public:
  IdpfFontStream(Print& output, const Sha1::Digest& key) : ObfuscatedFontStream(output, key.data(), key.size(), 1040) {}
};
