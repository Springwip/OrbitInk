#include <gtest/gtest.h>

#include <random>
#include <vector>

#include "TxtLineBreak.h"

namespace {
size_t measured = 0;

// Spaces and the letter i are narrow, as in the reading fonts.
int width(const std::string& text) {
  measured += text.size();
  int total = 0;
  for (const char c : text) {
    if ((c & 0xC0) != 0x80) total += c == ' ' || c == 'i' ? 5 : 12;
  }
  return total;
}

std::vector<std::string> wrap(const std::string& line, const int maxWidth) {
  std::vector<std::string> rows;
  for (size_t at = 0; at < line.size();) {
    const size_t length = txtLineLength(line, at, maxWidth, width);
    rows.push_back(line.substr(at, length));
    at += length;
    if (at < line.size() && line[at] == ' ') at++;
  }
  return rows;
}

// The rule as it was first written: measure the whole rest, then give words back.
std::vector<std::string> wrapFromTheEnd(std::string line, const int maxWidth) {
  std::vector<std::string> rows;
  while (!line.empty()) {
    size_t cut = line.size();
    while (cut > 0 && width(line.substr(0, cut)) > maxWidth) {
      const size_t space = line.rfind(' ', cut - 1);
      if (space != std::string::npos && space > 0) {
        cut = space;
      } else {
        cut--;
        while (cut > 0 && (line[cut] & 0xC0) == 0x80) cut--;
      }
    }
    if (cut == 0) {
      cut = 1;
      while (cut < line.size() && (line[cut] & 0xC0) == 0x80) cut++;
    }
    rows.push_back(line.substr(0, cut));
    line = line.substr(cut < line.size() && line[cut] == ' ' ? cut + 1 : cut);
  }
  return rows;
}

std::string randomLine(std::mt19937& random, const size_t pieces, const int spaceEvery) {
  static const char* const PIECES[] = {"a", "i", "é", "漢", "€", "W"};
  std::string line;
  for (size_t i = 0; i < pieces; i++) line += random() % spaceEvery == 0 ? " " : PIECES[random() % 6];
  return line;
}
}  // namespace

TEST(TxtLineBreak, LinesAreTheSameAsWithTheWholeParagraphMeasured) {
  std::mt19937 random(7);
  for (int round = 0; round < 600; round++) {
    const std::string line = randomLine(random, 1 + random() % 400, round % 3 == 0 ? 1000 : 2 + round % 9);
    const int maxWidth = round % 50 == 0 ? 3 : 60 + random() % 900;
    ASSERT_EQ(wrap(line, maxWidth), wrapFromTheEnd(line, maxWidth)) << line << " in " << maxWidth;
  }
}

TEST(TxtLineBreak, TheCostFollowsTheLengthOfTheParagraph) {
  std::mt19937 random(7);
  for (const int spaceEvery : {6, 100000}) {
    const std::string line = randomLine(random, 4000, spaceEvery);
    measured = 0;
    wrap(line, 600);
    EXPECT_LT(measured, line.size() * 40) << spaceEvery;
  }
}
