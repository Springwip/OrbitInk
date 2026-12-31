#include <ToneLayer.h>
#include <gtest/gtest.h>

#include <array>
#include <cstring>

namespace {
constexpr int kWidthBytes = 2;  // 16 px
constexpr int kHeight = 8;

// A small panel: black pixels are drawn in `bw`, their greys in `tones`.
struct Panel {
  std::array<uint8_t, kWidthBytes * kHeight> bw;
  ToneLayer tones;

  Panel() { bw.fill(0xFF); }
  void black(const int x, const int y) { bw[y * kWidthBytes + x / 8] &= static_cast<uint8_t>(~(0x80 >> (x % 8))); }
  int level(const int x, const int y) const {
    std::array<uint8_t, kWidthBytes * 4 * kHeight> out{};
    EXPECT_TRUE(tones.compose(bw.data(), kWidthBytes, kHeight, out.data()));
    const uint8_t pair = out[y * kWidthBytes * 4 + x / 2];
    return x % 2 ? pair & 0x0F : pair >> 4;
  }
};
constexpr ToneLayer::Area kAll{0, 0, 16, 8};
}  // namespace

TEST(ToneLayer, PlainScreenStaysBlackAndWhite) {
  Panel panel;
  EXPECT_TRUE(panel.tones.empty());
  panel.black(3, 2);
  EXPECT_EQ(panel.level(3, 2), 15);
  EXPECT_EQ(panel.level(4, 2), 0);
}

TEST(ToneLayer, GreysLeaveTheRestOfTheirRowPlain) {
  Panel panel;
  for (const int x : {0, 7, 8, 11, 15}) panel.black(x, 4);
  panel.tones.surface({9, 4, 2, 1}, 3 * ToneLayer::kFull);
  constexpr int expected[16] = {15, 0, 0, 0, 0, 0, 0, 15, 15, 3, 3, 15, 0, 0, 0, 15};
  for (int x = 0; x < 16; ++x) EXPECT_EQ(panel.level(x, 4), expected[x]) << x;
}

TEST(ToneLayer, PaperAndInkTakeTheirOwnGrey) {
  Panel panel;
  panel.black(3, 2);
  panel.tones.surface(kAll, 2 * ToneLayer::kFull);
  EXPECT_EQ(panel.level(3, 2), 15);
  EXPECT_EQ(panel.level(4, 2), 2);
  panel.tones.ink(kAll, 6);
  EXPECT_EQ(panel.level(3, 2), 6);
  EXPECT_EQ(panel.level(4, 2), 2);
}

TEST(ToneLayer, FadeGoesFromOneGreyToTheOther) {
  Panel panel;
  ToneLayer::Fade fade;
  fade.x1 = 15;
  fade.from = 8 * ToneLayer::kFull;
  fade.via = 4 * ToneLayer::kFull;
  fade.viaPercent = 50;
  panel.tones.surface(kAll, fade);
  EXPECT_EQ(panel.level(0, 0), 8);
  EXPECT_EQ(panel.level(15, 0), 0);
  EXPECT_NEAR(panel.level(7, 0), 4, 1);
}

TEST(ToneLayer, ResetBringsBackWhitePaper) {
  Panel panel;
  panel.tones.surface(kAll, 3 * ToneLayer::kFull);
  panel.tones.reset({4, 0, 4, 8});
  EXPECT_EQ(panel.level(3, 0), 3);
  EXPECT_EQ(panel.level(4, 0), 0);
  EXPECT_EQ(panel.level(8, 0), 3);
  panel.tones.reset(kAll);
  EXPECT_TRUE(panel.tones.empty());
}

TEST(ToneLayer, ContoursMixInkAndPaper) {
  Panel panel;
  panel.tones.surface(kAll, 5 * ToneLayer::kFull);
  ASSERT_TRUE(panel.tones.openContours(kWidthBytes, kHeight));
  panel.black(3, 2);
  panel.tones.contour(3, 2, 12);
  panel.tones.contour(4, 2, 3);
  EXPECT_EQ(panel.level(3, 2), 13);  // 12 parts of ink, 3 of the paper's 5
  EXPECT_EQ(panel.level(4, 2), 7);
  // Drawn over since: the pixel no longer matches its contour.
  panel.black(4, 2);
  EXPECT_EQ(panel.level(4, 2), 15);
}

TEST(ToneLayer, RestoreBringsBackWhatAMomentaryBoxCovered) {
  Panel panel;
  panel.tones.surface({2, 1, 4, 4}, 4 * ToneLayer::kFull);
  ASSERT_TRUE(panel.tones.openContours(kWidthBytes, kHeight));
  panel.tones.contour(3, 2, 3);
  const auto before = panel.bw;
  const int edge = panel.level(3, 2);
  const uint32_t signature = panel.tones.signature();

  const ToneLayer::Area box{1, 1, 9, 5};
  auto patch = panel.tones.save(box);
  panel.tones.reset(box);
  panel.black(3, 2);
  panel.tones.contour(3, 2, 15);
  panel.tones.contour(8, 2, 4);
  EXPECT_NE(panel.tones.signature(), signature);

  panel.bw = before;
  panel.tones.restore(patch);
  EXPECT_EQ(panel.tones.signature(), signature);
  EXPECT_EQ(panel.level(3, 2), edge);
  EXPECT_EQ(panel.level(4, 2), 4);
  EXPECT_EQ(panel.level(8, 2), 0);
}
