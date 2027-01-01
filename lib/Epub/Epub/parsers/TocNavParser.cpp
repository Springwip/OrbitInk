#include "TocNavParser.h"

#include <FsHelpers.h>
#include <Logging.h>
#include <XmlParserUtils.h>

#include <algorithm>
#include <cstring>
#include <string_view>

#include "Epub/BookMetadataCache.h"
#include "TocLabel.h"

bool TocNavParser::setup() {
  parser = XML_ParserCreate(nullptr);
  if (!parser) {
    LOG_DBG("NAV", "Couldn't allocate memory for parser");
    return false;
  }

  XML_SetUserData(parser, this);
  acceptWindows1252(parser);
  XML_SetElementHandler(parser, startElement, endElement);
  XML_SetCharacterDataHandler(parser, characterData);
  return true;
}

TocNavParser::~TocNavParser() { destroyXmlParser(parser); }

size_t TocNavParser::write(const uint8_t data) { return write(&data, 1); }

size_t TocNavParser::write(const uint8_t* buffer, const size_t size) {
  if (!parser) return 0;

  const uint8_t* currentBufferPos = buffer;
  auto remainingInBuffer = size;

  while (remainingInBuffer > 0) {
    const auto toRead = remainingInBuffer < 1024 ? remainingInBuffer : 1024;
    const std::string_view chunk(reinterpret_cast<const char*>(currentBufferPos), toRead);
    if (ampersands.parse(parser, chunk, remainingSize == toRead) == XML_STATUS_ERROR) {
      LOG_DBG("NAV", "Parse error at line %lu: %s", XML_GetCurrentLineNumber(parser),
              XML_ErrorString(XML_GetErrorCode(parser)));
      destroyXmlParser(parser);
      return 0;
    }

    currentBufferPos += toRead;
    remainingInBuffer -= toRead;
    remainingSize -= toRead;
  }
  return size;
}

namespace {
// epub:type holds a list of words: "toc" or "toc landmarks".
bool hasTocType(const char* types) {
  constexpr std::string_view SPACES = " \t\r\n";
  for (std::string_view rest(types); !rest.empty();) {
    const size_t start = std::min(rest.find_first_not_of(SPACES), rest.size());
    rest.remove_prefix(start);
    const size_t end = std::min(rest.find_first_of(SPACES), rest.size());
    if (rest.substr(0, end) == "toc") return true;
    rest.remove_prefix(end);
  }
  return false;
}
}  // namespace

void XMLCALL TocNavParser::startElement(void* userData, const XML_Char* name, const XML_Char** atts) {
  auto* self = static_cast<TocNavParser*>(userData);

  // Track HTML structure loosely - we mainly care about finding <nav epub:type="toc">
  if (isXmlLocalName(name, "html")) {
    self->state = IN_HTML;
    return;
  }

  if (self->state == IN_HTML && isXmlLocalName(name, "body")) {
    self->state = IN_BODY;
    return;
  }

  // Look for <nav epub:type="toc"> anywhere in body (or nested elements)
  if (self->state >= IN_BODY && isXmlLocalName(name, "nav")) {
    for (int i = 0; atts[i]; i += 2) {
      if (isXmlLocalName(atts[i], "type") && hasTocType(atts[i + 1])) {
        self->state = IN_NAV_TOC;
        return;
      }
    }
    return;
  }

  // Only process ol/li/a if we're inside the toc nav
  if (self->state < IN_NAV_TOC) {
    return;
  }

  if (isXmlLocalName(name, "ol")) {
    self->olDepth++;
    self->state = IN_OL;
    return;
  }

  if (self->state == IN_OL && isXmlLocalName(name, "li")) {
    self->state = IN_LI;
    self->currentLabel.clear();
    self->currentHref.clear();
    return;
  }

  if (self->state == IN_LI && isXmlLocalName(name, "a")) {
    self->state = IN_ANCHOR;
    self->currentTitle.clear();
    for (int i = 0; atts[i]; i += 2) {
      if (strcmp(atts[i], "href") == 0) {
        self->currentHref = atts[i + 1];
      } else if (strcmp(atts[i], "title") == 0) {
        self->currentTitle = atts[i + 1];
      }
    }
    return;
  }

  // An image stands for its alternative text (HTML); its title is the next best name.
  if (self->state == IN_ANCHOR && isXmlLocalName(name, "img")) {
    const char* alt = "";
    for (int i = 0; atts[i]; i += 2) {
      if (strcmp(atts[i], "alt") == 0 && atts[i + 1][0] != '\0') {
        alt = atts[i + 1];
        break;
      }
      if (strcmp(atts[i], "title") == 0) alt = atts[i + 1];
    }
    appendTocLabel(self->currentLabel, alt, strlen(alt));
  }
}

void XMLCALL TocNavParser::characterData(void* userData, const XML_Char* s, const int len) {
  auto* self = static_cast<TocNavParser*>(userData);

  // Only collect text when inside an anchor within the TOC nav
  if (self->state == IN_ANCHOR) {
    appendTocLabel(self->currentLabel, s, static_cast<size_t>(len));
  }
}

void XMLCALL TocNavParser::endElement(void* userData, const XML_Char* name) {
  auto* self = static_cast<TocNavParser*>(userData);

  if (isXmlLocalName(name, "a") && self->state == IN_ANCHOR) {
    // Create TOC entry when closing anchor tag (we have all data now)
    trimTocLabel(self->currentLabel);
    if (self->currentLabel.empty()) {
      appendTocLabel(self->currentLabel, self->currentTitle.data(), self->currentTitle.size());
      trimTocLabel(self->currentLabel);
    }
    if (!self->currentLabel.empty() && !self->currentHref.empty()) {
      const std::string rawTarget = self->baseContentPath + self->currentHref;
      const size_t pos = rawTarget.find('#');
      const std::string rawPath = pos == std::string::npos ? rawTarget : rawTarget.substr(0, pos);
      std::string href = FsHelpers::normalisePath(FsHelpers::decodeUriEscapes(rawPath));
      std::string anchor;

      if (pos != std::string::npos) {
        anchor = FsHelpers::decodeUriEscapes(rawTarget.substr(pos + 1));
      }

      if (self->cache) {
        // olDepth gives us the nesting level (1-based from the outer ol)
        self->cache->createTocEntry(self->currentLabel, href, anchor, self->olDepth);
      }

      self->currentLabel.clear();
      self->currentHref.clear();
    }
    self->state = IN_LI;
    return;
  }

  if (isXmlLocalName(name, "li") && (self->state == IN_LI || self->state == IN_OL)) {
    self->state = IN_OL;
    return;
  }

  if (isXmlLocalName(name, "ol") && self->state >= IN_NAV_TOC) {
    self->olDepth--;
    if (self->olDepth == 0) {
      self->state = IN_NAV_TOC;
    } else {
      self->state = IN_LI;  // Back to parent li
    }
    return;
  }

  if (isXmlLocalName(name, "nav") && self->state >= IN_NAV_TOC) {
    self->state = IN_BODY;
    return;
  }
}
