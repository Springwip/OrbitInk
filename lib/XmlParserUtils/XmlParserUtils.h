#pragma once

#include <expat.h>

#include <cstring>

// Name without its namespace prefix: "ncx:navPoint" and "navPoint" are the same element.
inline const XML_Char* xmlLocalName(const XML_Char* name) {
  const XML_Char* colon = strrchr(name, ':');
  return colon ? colon + 1 : name;
}

inline bool isXmlLocalName(const XML_Char* name, const char* expected) {
  return strcmp(xmlLocalName(name), expected) == 0;
}

// Safely tear down an expat parser: stop processing, clear callbacks, free, and null the pointer.
inline void destroyXmlParser(XML_Parser& parser) {
  if (!parser) return;
  XML_StopParser(parser, XML_FALSE);
  XML_SetElementHandler(parser, nullptr, nullptr);
  XML_SetCharacterDataHandler(parser, nullptr);
  XML_ParserFree(parser);
  parser = nullptr;
}
