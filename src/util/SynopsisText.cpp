#include "SynopsisText.h"

#include <strings.h>

#include <algorithm>
#include <cstring>

namespace synopsis_text {
namespace {

// The tag after '<' (and an optional '/') ends a paragraph.
bool blockTag(const std::string& source, const size_t open) {
  size_t i = open + 1;
  if (i < source.size() && source[i] == '/') ++i;
  static constexpr const char* kBlocks[] = {"p", "br", "div", "li", "h1", "h2", "h3", "h4", "h5", "h6"};
  for (const char* name : kBlocks) {
    const size_t length = strlen(name);
    if (source.size() < i + length || strncasecmp(source.c_str() + i, name, length) != 0) continue;
    const char after = i + length < source.size() ? source[i + length] : '>';
    if (after == '>' || after == ' ' || after == '/' || after == '\t' || after == '\n') return true;
  }
  return false;
}

// Drops a cut UTF-8 sequence at the end, then marks the cut.
void endCut(std::string& out, const size_t maxBytes) {
  constexpr char kEllipsis[] = "\xE2\x80\xA6";
  const size_t room = maxBytes > sizeof(kEllipsis) - 1 ? maxBytes - (sizeof(kEllipsis) - 1) : 0;
  if (out.size() > room) out.resize(room);
  size_t lead = out.size();
  while (lead > 0 && (static_cast<unsigned char>(out[lead - 1]) & 0xC0) == 0x80) --lead;
  if (lead > 0) {
    const auto first = static_cast<unsigned char>(out[lead - 1]);
    const size_t want = first >= 0xF0 ? 4 : first >= 0xE0 ? 3 : first >= 0xC0 ? 2 : 1;
    if (out.size() - (lead - 1) < want) out.resize(lead - 1);
  }
  while (!out.empty() && (out.back() == ' ' || out.back() == '\n')) out.pop_back();
  out.append(kEllipsis);
}
}  // namespace

std::string plain(const std::string& source, const size_t maxBytes) {
  std::string out;
  out.reserve(std::min(source.size(), maxBytes));
  bool inTag = false;
  bool space = false;
  bool paragraph = false;
  int newlines = 0;
  for (size_t i = 0; i < source.size(); ++i) {
    const char c = source[i];
    if (inTag) {
      if (c == '>') inTag = false;
      continue;
    }
    if (c == '<') {
      inTag = true;
      if (blockTag(source, i))
        paragraph = true;
      else
        space = true;
      continue;
    }
    const char* replacement = nullptr;
    size_t skip = 0;
    if (c == '&') {
      static constexpr struct {
        const char* entity;
        const char* text;
      } kEntities[] = {{"&nbsp;", " "},
                       {"&amp;", "&"},
                       {"&quot;", "\""},
                       {"&#39;", "'"},
                       {"&apos;", "'"},
                       {"&lt;", "<"},
                       {"&gt;", ">"},
                       {"&rsquo;", "\xE2\x80\x99"},
                       {"&laquo;", "\xC2\xAB"},
                       {"&raquo;", "\xC2\xBB"},
                       {"&hellip;", "\xE2\x80\xA6"}};
      for (const auto& entry : kEntities) {
        const size_t length = strlen(entry.entity);
        if (source.compare(i, length, entry.entity) == 0) {
          replacement = entry.text;
          skip = length - 1;
          break;
        }
      }
    }
    if (c == '\n' && ++newlines >= 2) paragraph = true;
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || (replacement && replacement[0] == ' ')) {
      space = true;
      i += skip;
      continue;
    }
    newlines = 0;
    if (!out.empty() && (paragraph || space)) out.push_back(paragraph ? '\n' : ' ');
    space = false;
    paragraph = false;
    if (replacement) {
      out.append(replacement);
      i += skip;
    } else {
      out.push_back(c);
    }
    if (out.size() > maxBytes) {
      endCut(out, maxBytes);
      break;
    }
  }
  return out;
}

std::string flat(const std::string& text) {
  std::string out = text;
  std::replace(out.begin(), out.end(), '\n', ' ');
  return out;
}
}  // namespace synopsis_text
