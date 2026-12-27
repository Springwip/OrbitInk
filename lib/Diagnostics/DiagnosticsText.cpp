#include "DiagnosticsText.h"

#include <cctype>
#include <cstring>

namespace diag {
namespace {

bool equalsIgnoreCase(const char* a, size_t aLength, const char* b) {
  const size_t bLength = strlen(b);
  if (aLength != bLength) return false;
  for (size_t i = 0; i < aLength; ++i) {
    if (tolower(static_cast<unsigned char>(a[i])) != tolower(static_cast<unsigned char>(b[i]))) return false;
  }
  return true;
}

bool startsWithIgnoreCase(const char* text, size_t length, const char* prefix) {
  const size_t prefixLength = strlen(prefix);
  if (length < prefixLength) return false;
  for (size_t i = 0; i < prefixLength; ++i) {
    if (tolower(static_cast<unsigned char>(text[i])) != tolower(static_cast<unsigned char>(prefix[i]))) return false;
  }
  return true;
}

bool containsIgnoreCase(const char* text, const char* needle) {
  const size_t needleLength = strlen(needle);
  size_t remaining = strlen(text);
  for (const char* p = text; remaining >= needleLength; ++p, --remaining) {
    if (startsWithIgnoreCase(p, remaining, needle)) return true;
  }
  return false;
}

struct OriginRule {
  const char* origin;
  Category category;
};

// Origin tags as the firmware writes them (see `LOG_*("TAG", ...)`); anything else is System.
constexpr OriginRule ORIGIN_RULES[] = {
    {"BOOT", Category::Boot},        {"MAIN", Category::Boot},
    {"BOOTMEM", Category::Boot},     {"CRASH", Category::Boot},
    {"DIAG", Category::Boot},        {"GFX", Category::Display},
    {"EPD", Category::Display},      {"DISP", Category::Display},
    {"CAL", Category::Display},      {"SCR", Category::Display},
    {"BookOrbit", Category::Sync},   {"KOSync", Category::Sync},
    {"StatsSync", Category::Sync},   {"SYNC", Category::Sync},
    {"ReadingSync", Category::Sync}, {"SyncPrep", Category::Sync},
    {"SyncLog", Category::Sync},     {"SyncBooks", Category::Sync},
    {"USBSync", Category::Sync},     {"ClippingsSync", Category::Sync},
    {"BOQ", Category::Sync},         {"BOB", Category::Sync},
    {"BOS", Category::Sync},         {"BOA", Category::Sync},
    {"KRS", Category::Sync},         {"StatsOrigin", Category::Sync},
    {"NBPS", Category::Sync},        {"WIFI", Category::Network},
    {"HTTP", Category::Network},     {"WEB", Category::Network},
    {"OTA", Category::Network},      {"DAV", Category::Network},
    {"WS", Category::Network},       {"XFER", Category::Network},
    {"OPDS", Category::Network},     {"ASSET", Category::Network},
    {"FW", Category::Network},       {"WOLFSSL", Category::Network},
    {"PWR", Category::Power},        {"PM", Category::Power},
    {"SLP", Category::Power},        {"BATLOG", Category::Power},
    {"LIGHT", Category::Power},      {"FrontlightMgr", Category::Power},
    {"CLK", Category::Power},        {"EBP", Category::Reader},
    {"ERS", Category::Reader},       {"EHP", Category::Reader},
    {"PGE", Category::Reader},       {"XTC", Category::Reader},
    {"TXB", Category::Reader},       {"READER", Category::Reader},
    {"TTF", Category::Reader},       {"CSS", Category::Reader},
    {"PERF", Category::Perf},        {"HEAP", Category::Perf},
    {"MEM", Category::Perf},         {"Arena", Category::Perf},
    {"BENCH", Category::Perf},
};

// Origins whose messages name Wi-Fi networks or servers: only their lead-in is kept.
constexpr const char* SENSITIVE_ORIGINS[] = {"WCS", "OPS", "KOAuth"};

// Words the journal writes right before the name of a server.
constexpr const char* SERVER_LEAD_IN = "connection to";

// Keys whose value is personal (`ssid=Home`, `user=alice`): the value is replaced. The words
// that announce a server or a Wi-Fi network come last, with a space instead of the '='.
constexpr const char* SENSITIVE_KEYS[] = {"ssid",  "bssid",        "user",    "username", "host",
                                          "name",  "url",          "server",  "title",    "author",
                                          "email", SERVER_LEAD_IN, "joining", "joined",   "not join"};
constexpr size_t FIRST_LEAD_IN = 11;
static_assert(SENSITIVE_KEYS[FIRST_LEAD_IN] == SERVER_LEAD_IN);

// Servers every reader talks to: their name says nothing about the user.
constexpr const char* PUBLIC_HOSTS[] = {"github.com", "github.io", "githubusercontent.com"};

constexpr const char* FILE_EXTENSIONS[] = {".epub", ".xtch", ".xtc", ".txt", ".pdf", ".cbz", ".fb2", ".md",
                                           ".html", ".jpeg", ".jpg", ".png", ".bmp", ".gif", ".ttf", ".otf"};

bool isHex(char c) { return isxdigit(static_cast<unsigned char>(c)) != 0; }
bool isAlnum(char c) { return isalnum(static_cast<unsigned char>(c)) != 0; }
bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isValueEnd(char c) {
  return c == '\0' || c == ' ' || c == '\n' || c == ',' || c == ')' || c == ']' || c == ';' || c == '"' || c == '\'';
}
// True when `line[i]` is the space before another "key=" pair.
bool nextKeyStarts(const char* line, size_t length, size_t i) {
  if (line[i] != ' ' && line[i] != ',') return false;
  size_t j = i + 1;
  while (j < length && (line[j] == ' ' || line[j] == '(')) ++j;
  const size_t keyStart = j;
  while (j < length && (isalpha(static_cast<unsigned char>(line[j])) || line[j] == '_')) ++j;
  return j > keyStart && j < length && line[j] == '=';
}
bool isPublicHost(const char* name, size_t length) {
  for (const char* host : PUBLIC_HOSTS) {
    const size_t size = strlen(host);
    if (length >= size && memcmp(name + length - size, host, size) == 0) return true;
  }
  return false;
}
bool isEmailChar(char c) { return isAlnum(c) || c == '.' || c == '_' || c == '%' || c == '+' || c == '-'; }

class Output {
 public:
  Output(char* out, size_t capacity) : out_(out), limit_(capacity > 0 ? capacity - 1 : 0) {}
  void put(char c) {
    if (used_ < limit_) out_[used_++] = c;
  }
  void put(const char* text, size_t length) {
    for (size_t i = 0; i < length; ++i) put(text[i]);
  }
  void put(const char* text) { put(text, strlen(text)); }
  size_t finish(bool endsWithNewline) {
    if (limit_ == 0) {
      return 0;
    }
    if (endsWithNewline && (used_ == 0 || out_[used_ - 1] != '\n')) {
      if (used_ >= limit_) used_ = limit_ - 1;
      out_[used_++] = '\n';
    }
    out_[used_] = '\0';
    return used_;
  }

 private:
  char* out_;
  size_t limit_;
  size_t used_ = 0;
};

// Length of an IPv4 address at `p`, or 0.
size_t ipv4Length(const char* p, size_t remaining) {
  size_t i = 0;
  for (int part = 0; part < 4; ++part) {
    size_t digits = 0;
    while (i < remaining && isDigit(p[i]) && digits < 4) {
      ++i;
      ++digits;
    }
    if (digits == 0 || digits > 3) return 0;
    if (part < 3) {
      if (i >= remaining || p[i] != '.') return 0;
      ++i;
    }
  }
  if (i < remaining && (isDigit(p[i]) || (p[i] == '.' && i + 1 < remaining && isDigit(p[i + 1])))) return 0;
  return i;
}

// Length of a MAC address (aa:bb:cc:dd:ee:ff) at `p`, or 0.
size_t macLength(const char* p, size_t remaining) {
  if (remaining < 17) return 0;
  for (size_t i = 0; i < 17; ++i) {
    if (i % 3 == 2) {
      if (p[i] != ':' && p[i] != '-') return 0;
    } else if (!isHex(p[i])) {
      return 0;
    }
  }
  return (remaining > 17 && isHex(p[17])) ? 0 : 17;
}

// Length of a run of exactly `count` hex digits at `p`, or 0.
size_t hexRunLength(const char* p, size_t remaining, size_t count) {
  if (remaining < count) return 0;
  for (size_t i = 0; i < count; ++i) {
    if (!isHex(p[i])) return 0;
  }
  return (remaining > count && isAlnum(p[count])) ? 0 : count;
}

// Length of an e-mail address at `p` (token start), or 0.
size_t emailLength(const char* p, size_t remaining) {
  size_t i = 0;
  while (i < remaining && isEmailChar(p[i]) && p[i] != '.') ++i;
  while (i < remaining && isEmailChar(p[i])) ++i;
  if (i == 0 || i >= remaining || p[i] != '@') return 0;
  ++i;
  const size_t domainStart = i;
  bool dot = false;
  while (i < remaining && (isAlnum(p[i]) || p[i] == '-' || p[i] == '.')) {
    if (p[i] == '.') dot = true;
    ++i;
  }
  while (i > domainStart && p[i - 1] == '.') --i;
  return (dot && i > domainStart + 2) ? i : 0;
}

// Length of a URL at `p` ("scheme://..."), and of its scheme.
size_t urlLength(const char* p, size_t remaining, size_t& schemeLength) {
  size_t i = 0;
  while (i < remaining && isalpha(static_cast<unsigned char>(p[i])) && i < 10) ++i;
  if (i < 2 || i + 3 > remaining || strncmp(p + i, "://", 3) != 0) return 0;
  schemeLength = i;
  i += 3;
  while (i < remaining && p[i] != ' ' && p[i] != '\n' && p[i] != '"' && p[i] != '\'' && p[i] != ')' && p[i] != ']' &&
         p[i] != '>') {
    ++i;
  }
  return i;
}

// A user file path at `p` ('/' at a token start, not an app folder): length up to and
// including a known extension, plus the extension's index.
size_t userPathLength(const char* p, size_t remaining, const char*& extension) {
  if (remaining < 2 || p[0] != '/' || p[1] == '/' || p[1] == '.') return 0;
  for (size_t i = 1; i < remaining && p[i] != '\n' && p[i] != '"'; ++i) {
    if (p[i] != '.') continue;
    for (const char* ext : FILE_EXTENSIONS) {
      const size_t extLength = strlen(ext);
      if (startsWithIgnoreCase(p + i, remaining - i, ext) &&
          (i + extLength >= remaining || !isAlnum(p[i + extLength]))) {
        extension = ext;
        return i + extLength;
      }
    }
  }
  return 0;
}

}  // namespace

const char* categoryCode(const Category category) {
  switch (category) {
    case Category::Boot:
      return "BOOT";
    case Category::System:
      return "SYST";
    case Category::Display:
      return "DISP";
    case Category::Vcom:
      return "VCOM";
    case Category::Sync:
      return "SYNC";
    case Category::Network:
      return "NETW";
    case Category::Power:
      return "POWR";
    case Category::Reader:
      return "READ";
    case Category::Perf:
      return "PERF";
    case Category::Count:
      break;
  }
  return "SYST";
}

Category categorize(const char* origin, const char* message) {
  if (message && containsIgnoreCase(message, "vcom")) return Category::Vcom;
  if (!origin) return Category::System;
  const size_t length = strlen(origin);
  for (const auto& rule : ORIGIN_RULES) {
    if (equalsIgnoreCase(origin, length, rule.origin)) return rule.category;
  }
  return Category::System;
}

bool parseLine(const char* line, const size_t length, ParsedLine& out) {
  // "[123] [INF] [ORIGIN] message"
  if (length < 12 || line[0] != '[') return false;
  const char* end = line + length;
  const char* p = static_cast<const char*>(memchr(line, ']', length));
  if (!p || p + 7 > end || p[1] != ' ' || p[2] != '[' || p[6] != ']') return false;
  const char* level = p + 3;
  p += 7;
  if (p + 3 > end || p[0] != ' ' || p[1] != '[') return false;
  const char* origin = p + 2;
  const char* originEnd = static_cast<const char*>(memchr(origin, ']', static_cast<size_t>(end - origin)));
  if (!originEnd) return false;
  out.level = level;
  out.origin = origin;
  out.originLength = static_cast<size_t>(originEnd - origin);
  out.message = (originEnd + 2 <= end) ? originEnd + 2 : end;
  return true;
}

size_t sanitizeLine(const char* origin, const size_t originLength, const char* line, const size_t length, char* out,
                    const size_t capacity) {
  Output o(out, capacity);
  const bool newline = length > 0 && line[length - 1] == '\n';
  if (origin) {
    for (const char* sensitive : SENSITIVE_ORIGINS) {
      if (!equalsIgnoreCase(origin, originLength, sensitive)) continue;
      const char* messageStart = origin + originLength;
      const char* lineEnd = line + length;
      const char* colon =
          static_cast<const char*>(memchr(messageStart, ':', static_cast<size_t>(lineEnd - messageStart)));
      const size_t keep = colon ? static_cast<size_t>(colon - line) : static_cast<size_t>(messageStart - line) + 1;
      o.put(line, keep < length ? keep : length);
      o.put(": <redacted>");
      return o.finish(newline);
    }
  }

  size_t i = 0;
  while (i < length) {
    const char c = line[i];
    const size_t remaining = length - i;
    const char previous = i > 0 ? line[i - 1] : ' ';
    const bool tokenStart = !isAlnum(previous) && previous != '.' && previous != '_' && previous != '-';

    size_t schemeLength = 0;
    if (tokenStart && isalpha(static_cast<unsigned char>(c))) {
      const size_t url = urlLength(line + i, remaining, schemeLength);
      if (url > 0) {
        o.put(line + i, schemeLength + 3);
        o.put("<url>");
        i += url;
        continue;
      }
    }
    if (tokenStart && isAlnum(c)) {
      bool keyMatched = false;
      for (const char* const& entry : SENSITIVE_KEYS) {
        const char* key = entry;
        const size_t keyLength = strlen(key);
        if (!startsWithIgnoreCase(line + i, remaining, key) || keyLength >= remaining) continue;
        const char next = line[i + keyLength];
        size_t valueStart = 0;
        if (next == '=' || (next == ' ' && &entry >= SENSITIVE_KEYS + FIRST_LEAD_IN)) {
          valueStart = i + keyLength + 1;
        } else if (next == ':' && keyLength + 1 < remaining && line[i + keyLength + 1] == ' ') {
          valueStart = i + keyLength + 2;
        } else {
          continue;
        }
        size_t j = valueStart;
        // A value may hold spaces (a network name): it runs to the next " key=" or the end.
        while (j < length && line[j] != '\n' &&
               (next == ':' ? !isValueEnd(line[j]) : !nextKeyStarts(line, length, j)) &&
               (key != SERVER_LEAD_IN || line[j] != ':')) {
          ++j;
        }
        if (key == SERVER_LEAD_IN && isPublicHost(line + valueStart, j - valueStart)) valueStart = j;
        o.put(line + i, valueStart - i);
        if (j > valueStart) o.put("<redacted>");
        i = j;
        keyMatched = true;
        break;
      }
      if (keyMatched) continue;
    }
    if (tokenStart && isHex(c)) {
      size_t matched = macLength(line + i, remaining);
      if (matched > 0) {
        o.put("<mac>");
        i += matched;
        continue;
      }
      matched = hexRunLength(line + i, remaining, 32);
      if (matched > 0) {
        o.put("<hash>");
        i += matched;
        continue;
      }
    }
    if (tokenStart && isDigit(c)) {
      const size_t matched = ipv4Length(line + i, remaining);
      if (matched > 0) {
        o.put("<ip>");
        i += matched;
        continue;
      }
    }
    if (tokenStart && isEmailChar(c) && c != '.') {
      const size_t matched = emailLength(line + i, remaining);
      if (matched > 0) {
        o.put("<email>");
        i += matched;
        continue;
      }
    }
    if (tokenStart && startsWithIgnoreCase(line + i, remaining, "crossink-") &&
        hexRunLength(line + i + 9, remaining - 9, 12) == 12) {
      o.put("crossink-<id>");
      i += 9 + 12;
      continue;
    }
    if (c == '/' && (i == 0 || previous == ' ' || previous == '=' || previous == '\'' || previous == '"' ||
                     previous == '(' || previous == ':')) {
      const char* extension = nullptr;
      const size_t matched = userPathLength(line + i, remaining, extension);
      if (matched > 0) {
        o.put("<file>");
        o.put(extension);
        i += matched;
        continue;
      }
    }
    o.put(c);
    ++i;
  }
  return o.finish(newline);
}

}  // namespace diag
