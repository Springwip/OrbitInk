// What OrbitInk exchanges with BookOrbit and KOReader, against values they produced themselves. None of the
// expected values below comes from OrbitInk.
#include <gtest/gtest.h>

#include <memory>
#include <utility>

#include "BookOrbitAnnotations.h"
#include "ClockZone.h"
#include "HalStorage.h"
#include "KOReaderDocumentId.h"
#include "reading/ReadingStatsUtils.h"

namespace {
constexpr uint8_t ZURICH = 3;

int32_t offsetAt(const uint32_t utc) {
  return (static_cast<int32_t>(clockzone::offsetQAt(ZURICH, 48, utc)) - 48) * 900;
}
}  // namespace

// Printed by util.partialMD5 of KOReader f2b9777d with its own ffi/sha2.lua, under Lua 5.1, on files whose byte i
// is (31 i + 7 (i / 1024)) mod 256.
TEST(BookOrbitReferenceValues, ABookIsIdentifiedAsKOReaderDoes) {
  for (const auto& [size, hash] : {std::pair{1, "93b885adfe0da089cdf634904fd59f71"},
                                   {1023, "bb168571bc7ecc96a1da505efe605c9d"},
                                   {1024, "3b8c05811968feb743bfe7ba3189fc03"},
                                   {1025, "3035ce17103c2c26cd39ef000e30b805"},
                                   {4096, "182b81729d0b2f920afa4ea27da8eab8"},
                                   {5000, "96110935623aa781d4cb9ee00a63bc36"},
                                   {16384, "65348e70d87bcbbbfdaa4963e81f8a7c"},
                                   {70000, "0713b09bb41172badbb08cba7c1cc88e"},
                                   {263000, "8c6cffbb2f13379f8afde980c0a2be45"}}) {
    auto data = std::make_shared<fault_storage::Data>();
    for (int i = 0; i < size; i++) data->bytes.push_back(static_cast<uint8_t>(31 * i + 7 * (i / 1024)));
    fault_storage::card().files["/book.epub"] = data;
    EXPECT_EQ(KOReaderDocumentId::calculate("/book.epub"), hash) << size << " bytes";
  }
}

// md5(datetime|pos0), printed by KOReader's ffi/sha2.lua, which the BookOrbit plugin calls for its keys.
TEST(BookOrbitReferenceValues, AHighlightHasTheKeyOfTheKOReaderPlugin) {
  char key[BookOrbitAnnotationKey::DIGEST_SIZE] = {};
  ASSERT_TRUE(bookOrbitAnnotationKey("2026-07-15 23:30:00", "/body/DocFragment[3]/body/p[2]/text().5", key));
  EXPECT_STREQ(key, "3b3c7e3857da17b0bfe8f76bafd4cc0d");
  ASSERT_TRUE(
      bookOrbitAnnotationKey("2026-07-15 23:30:00", "/body/DocFragment[12]/body/div[1]/p[2]/span[3]/text()[2].5", key));
  EXPECT_STREQ(key, "57c141abe9b1b90de43924952ab2e513");
}

// KOReader dates a highlight with os.date: local time. BookOrbit 3.14.0 reads that datetime in the account's time
// zone, so a UTC one showed an hour or two early, or on the day before. Local times from the IANA database.
TEST(BookOrbitReferenceValues, AHighlightIsDatedInLocalTimeAsInKOReader) {
  for (const auto& [utc, local] : {std::pair{1784151000u, "2026-07-15 23:30:00"},
                                   {1784154600u, "2026-07-16 00:30:00"},
                                   {1798758900u, "2027-01-01 00:15:00"},
                                   {1792889400u, "2026-10-25 02:50:00"}}) {
    char datetime[20] = {};
    ASSERT_TRUE(bookOrbitFormatDatetime(bookOrbitHighlightIdentity(utc, offsetAt(utc), 0), datetime));
    EXPECT_STREQ(datetime, local);
  }
}

// 02:50 then, twenty minutes later, 02:10: a highlight under the watermark would never be uploaded.
TEST(BookOrbitReferenceValues, AHighlightMadeAfterTheAutumnChangeIsStillSent) {
  const uint32_t sent = bookOrbitHighlightIdentity(1792889400u, offsetAt(1792889400u), 0);
  const uint32_t later = bookOrbitHighlightIdentity(1792890600u, offsetAt(1792890600u), sent);
  EXPECT_LT(1792890600u + offsetAt(1792890600u), sent);
  EXPECT_GT(later, sent);
}

// BookOrbit 3.14.0, koreader-stats.util.ts: startsAtOpeningPage is `first.page <= 1`. Without it, a book read
// again in one sitting is not counted (checked on that server).
TEST(BookOrbitReferenceValues, TheFirstPageOfABookOpensANewRead) {
  EXPECT_LE(bookOrbitEventPage(0.025f, true, 10000), 1);
  EXPECT_EQ(bookOrbitEventPage(0.025f, false, 10000), 250);
  EXPECT_EQ(bookOrbitEventPage(1.0f, false, 10000), 10000);
  EXPECT_EQ(bookOrbitEventPage(1.0f, true, 10000), 10000);  // a book of one page is read to its end
}
