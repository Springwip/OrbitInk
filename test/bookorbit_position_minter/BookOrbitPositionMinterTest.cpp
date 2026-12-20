#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "BookOrbitAnnotationStore.h"
#include "BookOrbitBookmarkStore.h"
#include "BookOrbitPositionMinter.h"
#include "BookmarkStore.h"
#include "ChapterXPathResolver.h"
#include "ClippingStore.h"

namespace {
constexpr char kChapter[] = R"(<?xml version="1.0" encoding="utf-8"?>
<html xmlns="http://www.w3.org/1999/xhtml">
  <head><title>Positions</title></head>
  <body>
    <h1>Positions</h1>
    <p id="first">A blue kite rose over the field. The string hummed in the afternoon wind.</p>
    <p id="second">Later, the kite came down gently beside the old stone wall.</p>
  </body>
</html>)";

std::shared_ptr<Epub> epubWith(std::string xhtml) {
  std::vector<std::string> spine;
  spine.push_back(std::move(xhtml));
  return std::make_shared<Epub>(std::move(spine));
}

Bookmark bookmarkAt(const uint16_t spine, const uint32_t timestamp) {
  Bookmark bookmark{};
  bookmark.spineIndex = spine;
  bookmark.timestamp = timestamp;
  return bookmark;
}

Clipping clippingAt(const uint16_t spine, const uint32_t timestamp, const uint16_t paragraph) {
  Clipping clipping;
  clipping.spineIndex = spine;
  clipping.timestamp = timestamp;
  clipping.paragraphIndex = paragraph;
  return clipping;
}
}  // namespace

TEST(BookOrbitPositionMinter, RecoversTheBookmarkedPage) {
  EXPECT_EQ(BookOrbitPositionMinter::bookmarkPage(0.0f, 10), 0);
  EXPECT_EQ(BookOrbitPositionMinter::bookmarkPage(3.0f / 10.0f, 10), 3);
  EXPECT_EQ(BookOrbitPositionMinter::bookmarkPage(6.0f / 7.0f, 7), 6);
  // A bookmark from a longer layout lands on the last page, never past it.
  EXPECT_EQ(BookOrbitPositionMinter::bookmarkPage(1.0f, 10), 9);
  EXPECT_EQ(BookOrbitPositionMinter::bookmarkPage(0.5f, 0), 0);
}

TEST(BookOrbitPositionMinter, BookmarkPositionFallsBackToItsParagraph) {
  const auto epub = epubWith(kChapter);
  const std::string paragraph = ChapterXPathResolver::findXPathForParagraph(epub, 0, 2);
  ASSERT_FALSE(paragraph.empty());
  EXPECT_EQ(BookOrbitPositionMinter::resolveBookmarkPosition(epub, 0, std::nullopt, 2), paragraph);
  EXPECT_TRUE(BookOrbitPositionMinter::resolveBookmarkPosition(epub, 0, std::nullopt, UINT16_MAX).empty());
}

TEST(BookOrbitPositionMinter, BookmarkPositionPrefersTheVisibleTextOffset) {
  const auto epub = epubWith(kChapter);
  const std::string atOffset = ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 20);
  ASSERT_FALSE(atOffset.empty());
  EXPECT_EQ(BookOrbitPositionMinter::resolveBookmarkPosition(epub, 0, 20u, 2), atOffset);
}

TEST(BookOrbitPositionMinter, HighlightResolvesToItsText) {
  const auto epub = epubWith(kChapter);
  std::string pos0, pos1, source;
  BookOrbitPositionMinter::resolveHighlightPositions(epub, 0, 2, "The string hummed", pos0, pos1, source);
  EXPECT_FALSE(pos0.empty());
  EXPECT_NE(pos0, pos1);
  EXPECT_EQ(source, "The string hummed");
}

TEST(BookOrbitPositionMinter, UnknownHighlightTextFallsBackToTheParagraph) {
  const auto epub = epubWith(kChapter);
  std::string pos0, pos1, source = "untouched";
  BookOrbitPositionMinter::resolveHighlightPositions(epub, 0, 2, "nowhere in this chapter", pos0, pos1, source);
  EXPECT_EQ(pos0, ChapterXPathResolver::findXPathForParagraph(epub, 0, 2));
  EXPECT_EQ(pos1, pos0);
}

TEST(BookOrbitPositionMinter, BookmarkMatchesItsRecordByTimestampAndChapter) {
  std::vector<BookOrbitBookmarkRecord> records(1);
  records[0].timestamp = 100;
  records[0].spineIndex = 3;
  EXPECT_TRUE(BookOrbitPositionMinter::bookmarkHasPosition(bookmarkAt(3, 100), records));
  EXPECT_FALSE(BookOrbitPositionMinter::bookmarkHasPosition(bookmarkAt(4, 100), records));
  EXPECT_FALSE(BookOrbitPositionMinter::bookmarkHasPosition(bookmarkAt(3, 101), records));
  EXPECT_FALSE(BookOrbitPositionMinter::bookmarkHasPosition(bookmarkAt(3, 100), {}));
}

TEST(BookOrbitPositionMinter, OnlyDatedAnchoredLiveHighlightsOfTheChapterTakeAPosition) {
  EXPECT_TRUE(BookOrbitPositionMinter::highlightCanTakePosition(clippingAt(2, 50, 1), 2));
  EXPECT_FALSE(BookOrbitPositionMinter::highlightCanTakePosition(clippingAt(1, 50, 1), 2));
  EXPECT_FALSE(BookOrbitPositionMinter::highlightCanTakePosition(clippingAt(2, 0, 1), 2));
  EXPECT_FALSE(BookOrbitPositionMinter::highlightCanTakePosition(clippingAt(2, 50, UINT16_MAX), 2));
  Clipping orphaned = clippingAt(2, 50, 1);
  orphaned.orphaned = true;
  EXPECT_FALSE(BookOrbitPositionMinter::highlightCanTakePosition(orphaned, 2));
}

TEST(BookOrbitPositionMinter, HighlightMatchesItsRecordByTimestamp) {
  std::vector<BookOrbitAnnotationRecord> records(1);
  records[0].timestamp = 77;
  records[0].spineIndex = 9;  // the chapter is not part of the join
  EXPECT_TRUE(BookOrbitPositionMinter::highlightHasPosition(clippingAt(2, 77, 1), records));
  EXPECT_FALSE(BookOrbitPositionMinter::highlightHasPosition(clippingAt(2, 78, 1), records));
}

TEST(BookOrbitPositionMinter, BackfillsStartUnexamined) {
  const BookOrbitPositionMinter minter;
  EXPECT_EQ(minter.annotationBackfillSpine, -1);
  EXPECT_EQ(minter.bookmarkBackfillSpine, -1);
}
