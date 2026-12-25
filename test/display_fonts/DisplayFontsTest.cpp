#include <DisplayCharset.h>
#include <EpdFont.h>
#include <builtinFonts/display_19_bold.h>
#include <builtinFonts/title_14_bold.h>
#include <gtest/gtest.h>

#include <cstring>

namespace {
const EpdFont display(&display_19_bold);
const EpdFont title(&title_14_bold);
}  // namespace

// Every character the display fonts promise has a glyph, so a text that
// passes display_charset::fits never draws a hole.
TEST(DisplayFonts, CoverTheirCharacterSet) {
  for (const auto* font : {&display, &title}) {
    for (uint32_t cp = 0x20; cp <= 0x2100; ++cp) {
      if (!display_charset::hasCodepoint(cp)) continue;
      EXPECT_TRUE(font->hasCodepoint(cp)) << "missing U+" << std::hex << cp;
    }
  }
}

// Latin only: the subset is what keeps the fonts small.
TEST(DisplayFonts, CarriesOnlyLatin) {
  EXPECT_TRUE(display.hasCodepoint('A'));
  EXPECT_TRUE(display.hasCodepoint(0x00E9));   // é
  EXPECT_FALSE(display.hasCodepoint(0x0416));  // Cyrillic Zhe
  EXPECT_FALSE(display.hasCodepoint(0x05D0));  // Hebrew Alef
}

// Tabular forms (Inter's tnum): every digit has the same advance, so a number keeps its
// width as its digits change and figures line up from one tile to the next.
TEST(DisplayFonts, DigitsAreTabular) {
  const EpdGlyph* zero = display.getGlyph('0');
  ASSERT_NE(zero, nullptr);
  for (char c = '1'; c <= '9'; ++c) {
    const EpdGlyph* digit = display.getGlyph(static_cast<unsigned char>(c));
    ASSERT_NE(digit, nullptr);
    EXPECT_EQ(digit->advanceX, zero->advanceX) << "digit '" << c << "'";
  }
}

TEST(DisplayFonts, BigNumbersAreTallerThanTheUiFont) {
  const auto digit = [](const EpdFont& font) { return static_cast<int>(font.getGlyph('0')->height); };
  // Inter 12 bold, the UI font big numbers used before, draws digits of 19 px.
  EXPECT_GT(digit(display), 19);
  // Book titles are smaller than the display font.
  EXPECT_LT(digit(title), digit(display));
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
