#pragma once

#include <ArduinoJson.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

// The dictionaries offered in Settings > Reading > Dictionaries: dictionaries.json, beside the
// archives in the OrbitInk-Assets repository, both made by scripts/build_dictionaries.py. An archive
// can be replaced or added there with its line of the list, without a new firmware.
namespace DictionaryCatalog {
inline constexpr int VERSION = 1;
inline constexpr size_t MAX_BYTES = 8192;  // the list itself, about 200 bytes a dictionary
inline constexpr size_t MAX_EDITIONS = 24;

struct Edition {
  std::string name;   // folder on the card, file stem and archive name
  std::string label;  // in the dictionary's own languages, so it needs no translation
  size_t bytes = 0;
  std::string sha256;
};

// The name becomes a path on the card and an address: plain characters only.
inline bool validName(const std::string& name) {
  return !name.empty() && name.size() <= 48 && name[0] != '-' &&
         std::all_of(name.begin(), name.end(),
                     [](const char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; });
}

inline bool validSha256(const std::string& digest) {
  return digest.size() == 64 && std::all_of(digest.begin(), digest.end(), [](const char c) {
           return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
         });
}

// False, with an empty list, when any line is not usable.
inline bool parse(const std::string& json, std::vector<Edition>& editions) {
  editions.clear();
  JsonDocument doc;
  if (json.size() > MAX_BYTES || deserializeJson(doc, json) || (doc["version"] | 0) != VERSION) return false;
  const auto rows = doc["dictionaries"].as<JsonArrayConst>();
  if (rows.size() == 0 || rows.size() > MAX_EDITIONS) return false;
  std::vector<Edition> parsed;
  parsed.reserve(rows.size());
  for (const JsonObjectConst row : rows) {
    Edition edition{row["name"] | "", row["label"] | "", row["size"] | size_t{0}, row["sha256"] | ""};
    if (!validName(edition.name) || edition.label.empty() || edition.label.size() > 64 || edition.bytes == 0 ||
        !validSha256(edition.sha256)) {
      return false;
    }
    parsed.push_back(std::move(edition));
  }
  editions = std::move(parsed);
  return true;
}
}  // namespace DictionaryCatalog
