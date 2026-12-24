#include <DisplayCharset.h>
#include <EpdFont.h>
#include <builtinFonts/display_19_bold.h>
#include <builtinFonts/display_24_bold.h>
#include <builtinFonts/title_14_bold.h>
#include <builtinFonts/title_18_bold.h>
#include <gtest/gtest.h>

#include <cstring>

namespace {
const EpdFont small(&display_19_bold);
const EpdFont large(&display_24_bold);
const EpdFont titleSmall(&title_14_bold);
const EpdFont titleLarge(&title_18_bold);
}  // namespace

// Every character the display fonts promise has a glyph at both sizes, so a text that
// passes display_charset::fits never draws a hole.
TEST(DisplayFonts, CoverTheirCharacterSet) {
  for (const auto* font : {&small, &large, &titleSmall, &titleLarge}) {
    for (uint32_t cp = 0x20; cp <= 0x2100; ++cp) {
      if (!display_charset::hasCodepoint(cp)) continue;
      EXPECT_TRUE(font->hasCodepoint(cp)) << "missing U+" << std::hex << cp;
    }
  }
}

// Latin only: the subset is what keeps the fonts small.
TEST(DisplayFonts, CarriesOnlyLatin) {
  EXPECT_TRUE(small.hasCodepoint('A'));
  EXPECT_TRUE(small.hasCodepoint(0x00E9));   // é
  EXPECT_FALSE(small.hasCodepoint(0x0416));  // Cyrillic Zhe
  EXPECT_FALSE(small.hasCodepoint(0x05D0));  // Hebrew Alef
}

// Tabular forms (Inter's tnum): every digit has the same advance, so a number keeps its
// width as its digits change and figures line up from one tile to the next.
TEST(DisplayFonts, DigitsAreTabular) {
  for (const auto* font : {&small, &large}) {
    const EpdGlyph* zero = font->getGlyph('0');
    ASSERT_NE(zero, nullptr);
    for (char c = '1'; c <= '9'; ++c) {
      const EpdGlyph* digit = font->getGlyph(static_cast<unsigned char>(c));
      ASSERT_NE(digit, nullptr);
      EXPECT_EQ(digit->advanceX, zero->advanceX) << "digit '" << c << "'";
    }
  }
}

// The two devices use different families, whose line metrics do not compare: what is drawn does.
TEST(DisplayFonts, BigNumbersAreTallerThanTheUiFont) {
  const auto digit = [](const EpdFont& font) { return static_cast<int>(font.getGlyph('0')->height); };
  // Inter 12 bold, the UI font big numbers used before, draws digits of 19 px.
  EXPECT_GT(digit(small), 19);
  EXPECT_GT(digit(large), digit(small));
  // Book titles sit between the UI font and the display font.
  EXPECT_LT(digit(titleSmall), digit(small));
  EXPECT_LT(digit(titleLarge), digit(large));
  EXPECT_GT(digit(titleLarge), digit(titleSmall));
}

TEST(DisplayCharset, AcceptsHomeValuesAndTitles) {
  for (const char* value : {"0", "12", "64%", "3h 12m", "8/40", "<1m", "1,234", "0.0", "+3", "-", "24 days",
                            "Mes lectures", "Biblioth\xC3\xA8que", "C\xC5\x93ur", "8\xE2\x80\xAFh"}) {
    EXPECT_TRUE(display_charset::fits(value)) << value;
  }
}

TEST(DisplayCharset, RejectsOtherScriptsAndEmptyValues) {
  for (const char* value : {"", "\xD0\x96", "\xD7\x90", "\xF0\x9F\x93\x96"}) {
    EXPECT_FALSE(display_charset::fits(value)) << value;
  }
  EXPECT_FALSE(display_charset::fits(nullptr));
}
