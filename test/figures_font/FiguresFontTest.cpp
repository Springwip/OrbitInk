#include <EpdFont.h>
#include <FiguresCharset.h>
#include <builtinFonts/figures_20_bold.h>
#include <builtinFonts/figures_28_bold.h>
#include <gtest/gtest.h>

#include <cstring>

namespace {
const EpdFont small(&figures_20_bold);
const EpdFont large(&figures_28_bold);
}  // namespace

// Every character the Home may draw in the figures font has a glyph at both sizes, so a
// value that passes figures_charset::fits never draws a hole.
TEST(FiguresFont, CoversItsCharacterSet) {
  for (const auto* font : {&small, &large}) {
    for (const char* c = figures_charset::kCharacters; *c != '\0'; ++c) {
      EXPECT_TRUE(font->hasCodepoint(static_cast<unsigned char>(*c))) << "missing '" << *c << "'";
    }
  }
}

// Nothing more: the subset is what keeps the fonts small.
TEST(FiguresFont, CarriesOnlyItsCharacterSet) {
  const size_t expected = std::strlen(figures_charset::kCharacters);
  EXPECT_EQ(sizeof(figures_20_boldGlyphs) / sizeof(figures_20_boldGlyphs[0]), expected);
  EXPECT_EQ(sizeof(figures_28_boldGlyphs) / sizeof(figures_28_boldGlyphs[0]), expected);
  EXPECT_FALSE(small.hasCodepoint('A'));
  EXPECT_FALSE(small.hasCodepoint(0x00E9));  // é
}

TEST(FiguresFont, BigNumbersAreTallerThanTheUiFont) {
  // Inter 12 bold, the UI font big numbers used before, has an ascender of 25 px.
  EXPECT_GT(figures_20_bold.ascender, 25);
  EXPECT_GT(figures_28_bold.ascender, figures_20_bold.ascender);
}

TEST(FiguresCharset, AcceptsHomeValues) {
  for (const char* value : {"0", "12", "64%", "3h 12m", "8/40", "<1m", "1,234", "0.0", "+3", "-"}) {
    EXPECT_TRUE(figures_charset::fits(value)) << value;
  }
}

TEST(FiguresCharset, RejectsWordsAndEmptyValues) {
  for (const char* value : {"", "Dec 14",
                            "14 d\xC3\xA9"
                            "c.",
                            "n/a", "12 days"}) {
    EXPECT_FALSE(figures_charset::fits(value)) << value;
  }
  EXPECT_FALSE(figures_charset::fits(nullptr));
}
