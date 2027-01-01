#pragma once

#include <expat.h>

#include <array>
#include <cstdint>
#include <cstring>

// Name without its namespace prefix: "ncx:navPoint" and "navPoint" are the same element.
inline const XML_Char* xmlLocalName(const XML_Char* name) {
  const XML_Char* colon = strrchr(name, ':');
  return colon ? colon + 1 : name;
}

inline bool isXmlLocalName(const XML_Char* name, const char* expected) {
  return strcmp(xmlLocalName(name), expected) == 0;
}

// Expat reads only UTF-8, UTF-16, ISO-8859-1 and ASCII by itself. Old Windows tools also
// declare windows-1252, which is ISO-8859-1 with punctuation in 0x80-0x9F.
inline int XMLCALL decodeWindows1252(void*, const XML_Char* name, XML_Encoding* info) {
  static constexpr const char* NAMES[] = {"windows-1252", "cp1252", "cp-1252"};
  bool known = false;
  for (const char* candidate : NAMES) known = known || strcasecmp(name, candidate) == 0;
  if (!known) return XML_STATUS_ERROR;

  static constexpr std::array<uint16_t, 32> PUNCTUATION = {
      0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
      0x2039, 0x0152, 0x008D, 0x017D, 0x008F, 0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
      0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178};
  for (int i = 0; i < 256; ++i) info->map[i] = i;
  for (size_t i = 0; i < PUNCTUATION.size(); ++i) info->map[0x80 + i] = PUNCTUATION[i];
  info->data = nullptr;
  info->convert = nullptr;
  info->release = nullptr;
  return XML_STATUS_OK;
}

inline void acceptWindows1252(XML_Parser parser) { XML_SetUnknownEncodingHandler(parser, decodeWindows1252, nullptr); }

// Safely tear down an expat parser: stop processing, clear callbacks, free, and null the pointer.
inline void destroyXmlParser(XML_Parser& parser) {
  if (!parser) return;
  XML_StopParser(parser, XML_FALSE);
  XML_SetElementHandler(parser, nullptr, nullptr);
  XML_SetCharacterDataHandler(parser, nullptr);
  XML_ParserFree(parser);
  parser = nullptr;
}
