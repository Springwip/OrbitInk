#pragma once

#include <ArduinoJson.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

// What the reader can download from the OrbitInk-Assets repository: dictionaries.json (made by
// scripts/build_dictionaries.py) and languages.json (scripts/build_languages.py), each beside its
// files. A file can be replaced or added there with its line of the list, without a new firmware.
namespace DownloadCatalog {
inline constexpr int VERSION = 1;
inline constexpr size_t MAX_BYTES = 8192;  // the list itself, about 200 bytes a file
inline constexpr size_t MAX_EDITIONS = 24;

struct Edition {
  std::string name;   // file stem, there and on the card
  std::string label;  // in its own language, so it needs no translation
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

// Reads the lines under `list`. False, with an empty list, when any line is not usable.
inline bool parse(const std::string& json, const char* list, std::vector<Edition>& editions) {
  editions.clear();
  JsonDocument doc;
  if (json.size() > MAX_BYTES || deserializeJson(doc, json) || (doc["version"] | 0) != VERSION) return false;
  const auto rows = doc[list].as<JsonArrayConst>();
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
}  // namespace DownloadCatalog
