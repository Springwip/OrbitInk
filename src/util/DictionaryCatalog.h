#pragma once

#include <cstddef>
#include <cstdint>

// The dictionaries offered in Settings > Reading > Dictionaries: fixed files on OrbitInk's own
// GitHub Pages site, made by scripts/build_dictionaries.py. The firmware carries their size and
// SHA-256, so a changed or damaged file is refused; a new edition gets a new folder there.
namespace DictionaryCatalog {
struct Edition {
  const char* name;   // folder on the card, file stem and archive name
  const char* label;  // in the dictionary's own languages, so it needs no translation
  size_t bytes;
  const char* sha256;
};

inline constexpr Edition EDITIONS[] = {
    {"wiktionnaire-fr", "Français", 50617852, "df38b447c626e8dfd2c104af4caff4438c0c9b83060725516de2e79b673e5730"},
    {"wiktionnaire-fr-leger", "Français léger", 26906641,
     "8e3437394da2c471ed70fdeefe2e27c20b954729731f634aeb33b73decd91130"},
    {"wikcionario-pt", "Português", 10789396, "04763cf7444eeac11b21ac913e52a8699be09ecd303fb7b7ad354c76860375b1"},
    {"wiktionary-en", "English", 50370496, "fbf7ceea155bb9c83524e84d9a3a55b1eb8a5e846bb9414f14d5be98f5cc6c00"},
    {"wiktionnaire-pt-fr", "Português-français", 2212589,
     "2ca8f249a1345b5a0dfcc3049a7863051072cbc62b9525a5af59845963c10ab7"},
    {"wiktionnaire-en-fr", "English-français", 6400538,
     "dd54681da8b9f891bf487347824b12396c90502993ed8bbc273702767918485e"},
};
}  // namespace DictionaryCatalog
