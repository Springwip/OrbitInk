#include <TouchContactProbe.h>
#include <gtest/gtest.h>

using TouchContactProbe::Kind;

namespace {
bool contact(const Kind kind, const uint8_t first, const uint8_t second = 0) {
  const uint8_t data[TouchContactProbe::BYTES] = {first, second};
  return TouchContactProbe::contactIn(kind, data);
}
}  // namespace

TEST(TouchContactProbeTest, ReadsTheControllersContactRegister) {
  EXPECT_EQ(TouchContactProbe::registerFor(Kind::GslData), 0x80);      // EEGO A4 GSLX680
  EXPECT_EQ(TouchContactProbe::registerFor(Kind::FocalStatus), 0x02);  // TD_STATUS
}

TEST(TouchContactProbeTest, GslFingerCountIsTheContact) {
  EXPECT_FALSE(contact(Kind::GslData, 0));
  EXPECT_TRUE(contact(Kind::GslData, 1));
  EXPECT_TRUE(contact(Kind::GslData, 10));
  EXPECT_FALSE(contact(Kind::GslData, 11));    // not a finger count
  EXPECT_FALSE(contact(Kind::GslData, 0xFF));  // controller not answering properly
}

TEST(TouchContactProbeTest, FocalStatusCountsFingersButNotTheLiftFrame) {
  EXPECT_FALSE(contact(Kind::FocalStatus, 0x00));
  EXPECT_TRUE(contact(Kind::FocalStatus, 0x01, 0x00));   // press down
  EXPECT_TRUE(contact(Kind::FocalStatus, 0x01, 0x80));   // contact (held)
  EXPECT_TRUE(contact(Kind::FocalStatus, 0x82, 0x80));   // high nibble is not the count
  EXPECT_FALSE(contact(Kind::FocalStatus, 0x01, 0x40));  // lift up: the finger is gone
  EXPECT_FALSE(contact(Kind::FocalStatus, 0x0F, 0x80));
  EXPECT_FALSE(contact(Kind::FocalStatus, 0xFF, 0xFF));
}

TEST(TouchContactProbeTest, UnknownControllerNeverReportsContact) {
  EXPECT_FALSE(contact(Kind::None, 1, 0));
  EXPECT_EQ(TouchContactProbe::registerFor(Kind::None), 0);
}

TEST(TouchContactProbeTest, PacerReadsAtMostOncePerInterval) {
  TouchContactProbe::Pacer pacer;
  EXPECT_TRUE(pacer.due(1000));
  EXPECT_FALSE(pacer.last());
  pacer.remember(1000, true);
  EXPECT_FALSE(pacer.due(1000));
  EXPECT_FALSE(pacer.due(1000 + TouchContactProbe::Pacer::INTERVAL_MS - 1));
  EXPECT_TRUE(pacer.last());  // the cached answer meanwhile
  EXPECT_TRUE(pacer.due(1000 + TouchContactProbe::Pacer::INTERVAL_MS));
  pacer.remember(1020, false);
  EXPECT_FALSE(pacer.last());
}

TEST(TouchContactProbeTest, PacerSurvivesTheMillisWrap) {
  TouchContactProbe::Pacer pacer;
  pacer.remember(0xFFFFFFF0u, false);
  EXPECT_FALSE(pacer.due(0xFFFFFFFFu));
  EXPECT_TRUE(pacer.due(0x00000004u));  // 20 ms later, past the wrap
}
