// Display order of mixed right-to-left text, against GNU FriBidi (see make_bidi_cases.py).
#include <BidiUtils.h>
#include <Utf8.h>
#include <gtest/gtest.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {
// OrbitInk also gives Arabic letters their joined shape, which is not the subject here.
std::string unshaped(const std::string& text) {
  static constexpr uint32_t LETTERS[][2] = {{0xFE8D, 0x627}, {0xFE8E, 0x627}, {0xFEA9, 0x62F}, {0xFEAA, 0x62F},
                                            {0xFEAD, 0x631}, {0xFEAE, 0x631}, {0xFEED, 0x648}, {0xFEEE, 0x648},
                                            {0xFEAB, 0x630}, {0xFEAC, 0x630}, {0xFEAF, 0x632}, {0xFEB0, 0x632}};
  std::string out;
  const auto* p = reinterpret_cast<const unsigned char*>(text.c_str());
  while (*p) {
    const auto* start = p;
    const uint32_t cp = utf8NextCodepoint(&p);
    std::string bytes(reinterpret_cast<const char*>(start), p - start);
    for (const auto& letter : LETTERS)
      if (letter[0] == cp)
        bytes = {static_cast<char>(0xC0 | (letter[1] >> 6)), static_cast<char>(0x80 | (letter[1] & 63))};
    out += bytes;
  }
  return out;
}
}  // namespace

TEST(BidiConformance, LinesAndWordsFollowTheUnicodeAlgorithm) {
  std::ifstream file(CONFORMANCE_CASES_DIR "/bidi.txt");
  ASSERT_TRUE(file);
  std::string row;
  int count = 0;
  while (std::getline(file, row)) {
    std::vector<std::string> cells;
    std::stringstream stream(row);
    for (std::string cell; std::getline(stream, cell, '\t');) cells.push_back(cell);
    ASSERT_EQ(cells.size(), 4u) << row;
    const bool rtl = cells[1] == "1";
    std::string actual;
    if (cells[0] == "T") {
      if (!BidiUtils::applyBidiVisual(cells[2].c_str(), actual, rtl)) actual = cells[2];
      actual = unshaped(actual);
    } else {
      std::vector<std::string> words;
      std::stringstream text(cells[2]);
      for (std::string word; std::getline(text, word, ' ');) words.push_back(word);
      std::vector<uint16_t> order;
      if (!BidiUtils::computeVisualWordOrder(words, rtl, order))
        for (size_t i = 0; i < words.size(); i++) order.push_back(static_cast<uint16_t>(i));
      for (const uint16_t i : order) actual += (actual.empty() ? "" : " ") + std::to_string(i);
    }
    EXPECT_EQ(actual, cells[3]) << cells[0] << " rtl=" << rtl << " " << cells[2];
    count++;
  }
  EXPECT_EQ(count, 2000);
}
