#include <BookOrbitCredentialStore.h>
#include <HalStorage.h>
#include <SynopsisCache.h>
#include <gtest/gtest.h>

#include <string>

#include "util/SynopsisText.h"

namespace {
constexpr char PATH[] = "/.orbitink/bookorbit_synopses.bin";

class SynopsisCacheTest : public ::testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    hostWritesUntilFailure = -1;
    BOOKORBIT_STORE.serverUrl = "https://books.example.test";
  }
};

std::string text(const int64_t id) { return "Synopsis of book " + std::to_string(id) + "."; }

std::string get(const int64_t id) {
  std::string out;
  return SynopsisCache::get(id, out) ? out : std::string("<none>");
}
}  // namespace

TEST_F(SynopsisCacheTest, StoresAndReadsBack) {
  EXPECT_EQ(get(7), "<none>");
  ASSERT_TRUE(SynopsisCache::put(7, "Sur une plan\xC3\xA8te de sable."));
  EXPECT_EQ(get(7), "Sur une plan\xC3\xA8te de sable.");
  EXPECT_EQ(get(8), "<none>");
}

TEST_F(SynopsisCacheTest, FileHasFixedVersionedLayout) {
  ASSERT_TRUE(SynopsisCache::put(1, text(1)));
  const auto* bytes = Storage.bytes(PATH);
  ASSERT_NE(bytes, nullptr);
  EXPECT_EQ(bytes->size(), 12u + SynopsisCache::kSlots * (14u + synopsis_text::kMaxBytes));
  EXPECT_EQ(std::string(bytes->begin(), bytes->begin() + 4), "OSY1");
}

TEST_F(SynopsisCacheTest, ReplacesABooksText) {
  ASSERT_TRUE(SynopsisCache::put(3, "old"));
  ASSERT_TRUE(SynopsisCache::put(3, "new text"));
  EXPECT_EQ(get(3), "new text");
}

TEST_F(SynopsisCacheTest, EvictsTheLeastRecentlyUsed) {
  for (int64_t id = 1; id <= SynopsisCache::kSlots; id++) ASSERT_TRUE(SynopsisCache::put(id, text(id)));
  // Book 1 is read again: book 2 is now the least recently used.
  EXPECT_EQ(get(1), text(1));
  ASSERT_TRUE(SynopsisCache::put(100, text(100)));
  EXPECT_EQ(get(2), "<none>");
  EXPECT_EQ(get(1), text(1));
  EXPECT_EQ(get(100), text(100));
  for (int64_t id = 3; id <= SynopsisCache::kSlots; id++) EXPECT_EQ(get(id), text(id)) << id;
}

TEST_F(SynopsisCacheTest, BoundsEachEntry) {
  std::string longText;
  while (longText.size() < 3 * synopsis_text::kMaxBytes) longText += "\xC3\xA9t\xC3\xA9 ";  // multi-byte text
  ASSERT_TRUE(SynopsisCache::put(5, longText));
  const std::string stored = get(5);
  EXPECT_LE(stored.size(), synopsis_text::kMaxBytes);
  EXPECT_GT(stored.size(), synopsis_text::kMaxBytes - 8);
  EXPECT_EQ(stored.substr(stored.size() - 3), "\xE2\x80\xA6");
}

TEST_F(SynopsisCacheTest, AnotherServerStartsAgain) {
  ASSERT_TRUE(SynopsisCache::put(4, text(4)));
  BOOKORBIT_STORE.serverUrl = "https://other.example.test";
  EXPECT_EQ(get(4), "<none>");
  ASSERT_TRUE(SynopsisCache::put(9, text(9)));
  EXPECT_EQ(get(9), text(9));
  EXPECT_EQ(get(4), "<none>");
}

TEST_F(SynopsisCacheTest, DamagedFileIsIgnoredThenReplaced) {
  Storage.open(PATH, O_RDWR | O_CREAT).write("junk", 4);
  EXPECT_EQ(get(1), "<none>");
  ASSERT_TRUE(SynopsisCache::put(1, text(1)));
  EXPECT_EQ(get(1), text(1));
}

TEST_F(SynopsisCacheTest, FailedWriteNeverShowsAnotherBooksText) {
  for (int64_t id = 1; id <= SynopsisCache::kSlots; id++) ASSERT_TRUE(SynopsisCache::put(id, text(id)));
  ASSERT_EQ(get(1), text(1));  // book 2 is now the least recently used
  hostWritesUntilFailure = 2;  // the counter and the emptied slot are written, the text is not
  EXPECT_FALSE(SynopsisCache::put(99, text(99)));
  hostWritesUntilFailure = -1;
  EXPECT_EQ(get(2), "<none>");  // its slot was given up, not left under book 2's name
  EXPECT_EQ(get(99), "<none>");
  EXPECT_EQ(get(3), text(3));  // the other books are untouched
  ASSERT_TRUE(SynopsisCache::put(99, text(99)));
  EXPECT_EQ(get(99), text(99));
}

TEST_F(SynopsisCacheTest, EmptyTextAndBadIdsAreRefused) {
  EXPECT_FALSE(SynopsisCache::put(1, ""));
  EXPECT_FALSE(SynopsisCache::put(0, "text"));
  EXPECT_EQ(get(0), "<none>");
}

TEST(SynopsisText, HtmlBecomesParagraphs) {
  EXPECT_EQ(synopsis_text::plain("<p>Un &amp; deux.</p><p>Trois<br/>quatre</p>"), "Un & deux.\nTrois\nquatre");
  EXPECT_EQ(synopsis_text::plain("  a  <i>b</i>\n c "), "a b c");
  EXPECT_EQ(synopsis_text::plain("Premier.\n\nSecond."), "Premier.\nSecond.");
  EXPECT_EQ(synopsis_text::flat("a\nb"), "a b");
}

TEST(SynopsisText, CutsOnACharacterBoundary) {
  const std::string cut = synopsis_text::plain("\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9", 6);
  EXPECT_EQ(cut, "\xC3\xA9\xE2\x80\xA6");
}
