// A cover either is whole under its name or is not there: reset, full card, failed close.
#include <CoverFile.h>
#include <gtest/gtest.h>

#include <string>

namespace {
const std::string COVER = "/epub/cover.bmp";
const std::string WHOLE = "HEADER" + std::string(64, 'x');

// As the converters: the header a byte at a time, its result ignored, then the rows.
bool convert(Print& out) {
  for (const char c : std::string("HEADER")) out.write(static_cast<uint8_t>(c));
  out.write(reinterpret_cast<const uint8_t*>(WHOLE.data()) + 6, 64);
  return true;
}

class CoverFileTest : public ::testing::Test {
 protected:
  void SetUp() override { Storage.reset(); }
  bool write() { return CoverFile::write("TEST", COVER, convert); }
  static std::string cover() {
    std::string bytes;
    if (!Storage.exists(COVER.c_str())) return "(none)";
    Storage.readFileToString("TEST", COVER, 1000, bytes);
    return bytes;
  }
  static bool leftover() { return Storage.exists((COVER + ".tmp").c_str()); }
};

TEST_F(CoverFileTest, PutsTheWholePictureInPlaceOfARejectedOne) {
  EXPECT_TRUE(write());
  EXPECT_EQ(cover(), WHOLE);
  EXPECT_TRUE(write());
  EXPECT_EQ(cover(), WHOLE);
  EXPECT_FALSE(leftover());
}

TEST_F(CoverFileTest, AFullCardLeavesNoPicture) {
  for (const int room : {0, 3, 6, 20}) {
    Storage.reset();
    Storage.faults().cardFreeBytes = room;
    EXPECT_FALSE(write()) << room;
    EXPECT_EQ(cover(), "(none)") << room;
    EXPECT_FALSE(leftover()) << room;
  }
}

TEST_F(CoverFileTest, AFailedCloseLeavesNoPicture) {
  Storage.faults().failClose.insert(COVER + ".tmp");
  EXPECT_FALSE(write());
  EXPECT_EQ(cover(), "(none)");
}

TEST_F(CoverFileTest, AFailedConversionKeepsWhatWasThere) {
  ASSERT_TRUE(write());
  EXPECT_FALSE(CoverFile::write("TEST", COVER, [](Print& out) { return convert(out) && false; }));
  EXPECT_EQ(cover(), WHOLE);
}

TEST_F(CoverFileTest, APowerCutNeverLeavesHalfAPicture) {
  for (int step = 0; step < 14; ++step) {
    Storage.reset();
    Storage.faults().powerCutAfter = step;
    write();
    EXPECT_TRUE(cover() == "(none)" || cover() == WHOLE) << step;
  }
}
}  // namespace
