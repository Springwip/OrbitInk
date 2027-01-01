#pragma once

#include <expat.h>
#include <strings.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string_view>

// EPUB allows only UTF-8 and UTF-16, but old conversion tools left books in the encodings of Windows,
// and other readers open them. Expat knows only ISO-8859-1, where 0x80-0x9F are control characters:
// as browsers do (WHATWG Encoding), what declares it is read as windows-1252, which has its curly
// quotes and dashes there.
namespace legacyencoding {
constexpr const char* WINDOWS_1252 = "windows-1252";

inline int XMLCALL decode(void*, const XML_Char* name, XML_Encoding* info) {
  const auto named = [name](const std::initializer_list<const char*> names) {
    for (const char* candidate : names) {
      if (strcasecmp(name, candidate) == 0) return true;
    }
    return false;
  };
  const bool latin9 = named({"iso-8859-15", "iso8859-15", "latin-9", "latin9"});
  if (!latin9 && !named({WINDOWS_1252, "cp1252", "cp-1252", "x-cp1252"})) return XML_STATUS_ERROR;

  for (int i = 0; i < 256; ++i) info->map[i] = i;
  if (latin9) {
    static constexpr uint16_t LATIN9[][2] = {{0xA4, 0x20AC}, {0xA6, 0x0160}, {0xA8, 0x0161}, {0xB4, 0x017D},
                                             {0xB8, 0x017E}, {0xBC, 0x0152}, {0xBD, 0x0153}, {0xBE, 0x0178}};
    for (const auto* entry : LATIN9) info->map[entry[0]] = entry[1];
  } else {
    static constexpr std::array<uint16_t, 32> PUNCTUATION = {
        0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
        0x2039, 0x0152, 0x008D, 0x017D, 0x008F, 0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
        0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178};
    for (size_t i = 0; i < PUNCTUATION.size(); ++i) info->map[0x80 + i] = PUNCTUATION[i];
  }
  info->data = nullptr;
  info->convert = nullptr;
  info->release = nullptr;
  return XML_STATUS_OK;
}

// Call before the first XML_Parse, with the first bytes of the file: the declaration is there.
inline void accept(XML_Parser parser, const std::string_view start) {
  XML_SetUnknownEncodingHandler(parser, decode, nullptr);
  if (start.substr(0, 5) != "<?xml") return;
  const std::string_view declaration = start.substr(0, start.find("?>"));
  size_t at = declaration.find("encoding");
  if (at == std::string_view::npos) return;
  at = declaration.find_first_of("\"'", at);
  if (at == std::string_view::npos) return;
  const std::string_view name = declaration.substr(at + 1, declaration.find(declaration[at], at + 1) - at - 1);
  for (const std::string_view latin1 : {"iso-8859-1", "iso8859-1", "latin1", "us-ascii"}) {
    if (name.size() == latin1.size() && strncasecmp(name.data(), latin1.data(), name.size()) == 0) {
      XML_SetEncoding(parser, WINDOWS_1252);
      return;
    }
  }
}
}  // namespace legacyencoding
