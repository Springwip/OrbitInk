#include <gtest/gtest.h>

// Include standard headers before the class/private macros below: libstdc++
// templates declared with `class` do not compile if first parsed under them.
#include <algorithm>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#define class struct
#define private public
#include "Epub/Section.h"
#include "Epub/parsers/ChapterHtmlSlimParser.h"
#undef private
#undef class

#include <GfxRenderer.h>

extern uint32_t testHyphenationIdentity;
extern bool testParserReadFails;
extern std::vector<BookMetadataCache::TocEntry> testTocEntries;
extern std::string testChapterHtml;

namespace {
constexpr uint8_t kFullVersion = 122;
constexpr uint8_t kPreRoundingFullVersion = 100;
constexpr uint8_t kPreRoundingPartialVersion = 0xD5;
constexpr uint8_t kStablePageFullVersion = 99;
constexpr uint8_t kStablePagePartialVersion = 0xD4;
constexpr uint8_t kPreDropCapFullVersion = 98;
constexpr uint8_t kPreDropCapPartialVersion = 0xD3;
constexpr uint8_t kPreImageAlignmentFullVersion = 94;
constexpr uint8_t kPreImageAlignmentPartialVersion = 0xCF;
constexpr uint8_t kPreFieldsetFullVersion = 93;
constexpr uint8_t kPreFieldsetPartialVersion = 0xCE;
constexpr uint8_t kS3BitmapFullVersion = 90;
constexpr uint8_t kPartialVersion = 0xEB;
constexpr uint8_t kS3BitmapPartialVersion = 0xCB;
constexpr uint8_t kC3BitmapFullVersion = 89;
constexpr uint8_t kC3BitmapPartialVersion = 0xCA;
constexpr uint8_t kPreviousFullVersion = 87;
constexpr uint8_t kParagraphSpacingFullVersion = 85;
constexpr uint8_t kBorderSuppressionFullVersion = 84;
constexpr uint8_t kPreviousPartialVersion = 0xC8;
constexpr uint8_t kParagraphSpacingPartialVersion = 0xC6;
constexpr uint8_t kBorderSuppressionPartialVersion = 0xC5;
constexpr uint8_t kOlderFullVersion = 79;
constexpr uint8_t kOlderPartialVersion = 0xF4;
constexpr uint8_t kEarlierFullVersion = 78;
constexpr uint8_t kEarlierPartialVersion = 0xF2;
constexpr uint8_t kLastReleaseFullVersion = 83;
constexpr uint8_t kLastReleasePartialVersion = 0xC4;
constexpr uint8_t kPreviousReleasePrepPartialVersion = 0x80;

ReaderRenderSpec renderSpec() {
  ReaderRenderSpec spec;
  spec.fontId = 3;
  spec.viewportWidth = 480;
  spec.viewportHeight = 800;
  spec.hyphenationEnabled = true;
  spec.wordSpacing = 2;
  return spec;
}

struct SectionHarness {
  Epub epub{"/books/test.epub", "/cache"};
  GfxRenderer renderer;
  Section section;
  explicit SectionHarness(EpubRenderMode mode = EpubRenderMode::OrbitInkDefault)
      : section(epub, 0, renderer, sectionCacheSuffixForRenderMode(mode)) {}
  ReaderRenderSpec spec = renderSpec();

  void begin(const std::vector<std::pair<std::string, uint16_t>>& anchors = {}) {
    auto context = makeUniqueNoThrow<Section::BuildContext>();
    ASSERT_NE(context, nullptr);
    context->tmpSectionPath = section.binTmpPath();
    context->parsePath = "/cache/test.html";
    context->parser = makeUniqueNoThrow<ChapterHtmlSlimParser>(
        epub, context->parsePath, renderer, spec.fontId, spec.lineCompression, spec.extraParagraphSpacing,
        spec.forceParagraphIndents, spec.paragraphAlignment, spec.viewportWidth, spec.viewportHeight,
        spec.hyphenationEnabled, spec.focusReadingEnabled, spec.guideReadingEnabled, spec.wordSpacing,
        [](std::unique_ptr<Page>, uint16_t, uint16_t, uint32_t, uint32_t) {}, spec.embeddedStyle, "", "",
        spec.imageRendering, std::vector<std::string>{}, nullptr, nullptr, spec.renderMode);
    ASSERT_NE(context->parser, nullptr);
    context->parser->anchorData.assign(anchors.begin(), anchors.end());
    section.build_ = std::move(context);
    ASSERT_TRUE(Storage.openFileForWrite("TEST", section.build_->tmpSectionPath, section.file));
    ASSERT_TRUE(section.writeSectionFileHeader(spec));
  }

  void appendPages(const size_t count) {
    for (size_t i = 0; i < count; ++i) {
      ASSERT_EQ(section.build_->pageIndex.prepareAppend(), SectionPageIndex::PrepareResult::Ready);
      const uint32_t offset = section.onPageComplete(std::make_unique<Page>());
      ASSERT_NE(offset, 0U);
      section.build_->pageIndex.appendPrepared({offset, static_cast<uint16_t>(i * 3U), static_cast<uint16_t>(i * 5U),
                                                static_cast<uint32_t>(i * 17U), static_cast<uint32_t>(i * 13U)});
    }
  }

  bool commit(const uint8_t version, const uint32_t consumed = 0, const uint32_t total = 0) {
    return section.commitBuildFile(version, consumed, total);
  }

  void finishSuccessfulCommit() {
    section.build_.reset();
    section.buildComplete_ = true;
  }
};

class SectionPersistenceTest : public testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    testTocEntries.clear();
    testHyphenationIdentity = 1;
    testParserReadFails = false;
    testChapterHtml.clear();
  }
};

TEST_F(SectionPersistenceTest, IsolatesChapterBucketsAndIgnoresLegacyFlatCaches) {
  SectionHarness harness;
  Section first(harness.epub, 31, harness.renderer);
  Section next(harness.epub, 32, harness.renderer);
  EXPECT_EQ(first.filePath, "/cache/layout/0/31.bin");
  EXPECT_EQ(next.filePath, "/cache/layout/1/32.bin");
  Storage.put("/cache/html/32.html", {1});
  Storage.put("/cache/sections/32.bin", {1});
  EXPECT_FALSE(next.hasHtmlCache());
  EXPECT_FALSE(next.loadSectionFile(harness.spec));
  Storage.put("/cache/content/1/32.html", {2});
  EXPECT_TRUE(next.hasHtmlCache());
  EXPECT_FALSE(first.hasHtmlCache());
}

TEST_F(SectionPersistenceTest, FullCommitReopensAndResolvesMetadataAcrossAChunkBoundary) {
  SectionHarness harness;
  harness.begin({{"chapter", 0}, {"boundary", 64}});
  harness.appendPages(65);
  ASSERT_TRUE(harness.commit(kFullVersion));
  harness.finishSuccessfulCommit();

  Section reopened(harness.epub, 0, harness.renderer);
  ASSERT_TRUE(reopened.loadSectionFile(harness.spec));
  EXPECT_FALSE(reopened.isPartial());
  EXPECT_EQ(reopened.pageCount, 65);
  EXPECT_EQ(reopened.findAnchor("boundary"), 64);
  EXPECT_EQ(reopened.getParagraphIndexForPage(63), 189);
  EXPECT_EQ(reopened.getParagraphIndexForPage(64), 192);
  EXPECT_EQ(reopened.getListItemIndexForPage(64), 320);
  EXPECT_EQ(reopened.getVisibleTextOffsetForPage(64), 1088U);
  EXPECT_EQ(reopened.getPageForParagraphIndex(192), 64);
  EXPECT_EQ(reopened.getPageForListItemIndex(320), 64);
  EXPECT_EQ(reopened.getPageForVisibleTextOffset(1088), 64);
  EXPECT_NE(reopened.loadPage(64), nullptr);
}

TEST_F(SectionPersistenceTest, ReadErrorKeepsTheCacheButATruncatedHeaderClearsIt) {
  SectionHarness harness;
  harness.begin({{"chapter", 0}});
  harness.appendPages(3);
  ASSERT_TRUE(harness.commit(kFullVersion));
  harness.finishSuccessfulCommit();
  const std::string path = "/cache/layout/0/0.bin";
  ASSERT_TRUE(Storage.exists(path.c_str()));
  const std::vector<uint8_t> committed = Storage.bytes(path);

  // The card fails after the magic and version: the file is whole, so it stays.
  Storage.failReadsAfter(path, 2);
  Section unreadable(harness.epub, 0, harness.renderer);
  EXPECT_FALSE(unreadable.loadSectionFile(harness.spec));
  ASSERT_TRUE(Storage.exists(path.c_str()));
  EXPECT_EQ(Storage.bytes(path), committed);

  // The card reads again: the kept cache opens as before.
  Storage.failReadsAfter(path, std::numeric_limits<size_t>::max());
  Section recovered(harness.epub, 0, harness.renderer);
  ASSERT_TRUE(recovered.loadSectionFile(harness.spec));
  EXPECT_EQ(recovered.pageCount, 3);

  // A file cut inside its header is a bad cache and is cleared.
  Storage.put(path, std::vector<uint8_t>(committed.begin(), committed.begin() + 8));
  Section truncated(harness.epub, 0, harness.renderer);
  EXPECT_FALSE(truncated.loadSectionFile(harness.spec));
  EXPECT_FALSE(Storage.exists(path.c_str()));
}

TEST_F(SectionPersistenceTest, FontStateReadErrorKeepsTheCache) {
  SectionHarness harness;
  harness.begin({{"chapter", 0}});
  harness.appendPages(3);
  ASSERT_TRUE(harness.commit(kFullVersion));
  harness.finishSuccessfulCommit();
  const std::string path = harness.section.filePath;
  const std::vector<uint8_t> committed = Storage.bytes(path);
  Section reference(harness.epub, 0, harness.renderer);
  ASSERT_TRUE(reference.loadSectionFile(harness.spec));

  // Whichever read of the header fails, the file is whole and stays.
  for (size_t reads = 0; reads < 40; ++reads) {
    Storage.put(path, committed);
    Storage.failReadsAfter(path, reads);
    Section unreadable(harness.epub, 0, harness.renderer);
    unreadable.loadSectionFile(harness.spec);
    ASSERT_TRUE(Storage.exists(path.c_str())) << "read " << reads;
    EXPECT_EQ(Storage.bytes(path), committed);
  }

  // Fonts the renderer cannot give back still clear the cache.
  Storage.put(path, committed);
  harness.renderer.publisherSignature = 5678;
  Section otherFonts(harness.epub, 0, harness.renderer);
  EXPECT_FALSE(otherFonts.loadSectionFile(harness.spec));
  EXPECT_FALSE(Storage.exists(path.c_str()));
}

TEST_F(SectionPersistenceTest, BuildStoppedByAReadErrorKeepsThePagesLaidOut) {
  testParserReadFails = true;
  SectionHarness harness;
  harness.begin({{"chapter", 0}});
  harness.appendPages(5);
  EXPECT_FALSE(harness.section.buildSomeMore(1));
  EXPECT_TRUE(harness.section.lastBuildStoppedByCardError());
  EXPECT_FALSE(harness.section.isBuilding());
  EXPECT_TRUE(harness.section.isPartial());
  EXPECT_EQ(harness.section.pageCount, 5);
  EXPECT_NE(harness.section.loadPage(4), nullptr);

  // A replay over that partial which fails before its first page keeps it too.
  const std::vector<uint8_t> partial = Storage.bytes(harness.section.filePath);
  SectionHarness replay;
  ASSERT_TRUE(replay.section.loadSectionFile(replay.spec));
  replay.begin();
  EXPECT_FALSE(replay.section.buildSomeMore(1));
  EXPECT_EQ(replay.section.pageCount, 5);
  EXPECT_EQ(Storage.bytes(replay.section.filePath), partial);

  // So does a rebuild whose chapter file does not open.
  Storage.put("/cache/content/0/0.html", {1});
  SectionHarness rebuild;
  ASSERT_TRUE(rebuild.section.loadSectionFile(rebuild.spec));
  EXPECT_FALSE(rebuild.section.startBuild(rebuild.spec));
  EXPECT_TRUE(rebuild.section.lastBuildStoppedByCardError());
  EXPECT_EQ(rebuild.section.pageCount, 5);
  ASSERT_TRUE(Storage.exists(rebuild.section.filePath.c_str()));
  EXPECT_EQ(Storage.bytes(rebuild.section.filePath), partial);
}

TEST_F(SectionPersistenceTest, BuildStoppedByItsContentStillDropsThePartial) {
  SectionHarness harness;
  harness.begin({{"chapter", 0}});
  harness.appendPages(5);
  ASSERT_TRUE(harness.commit(kPartialVersion, 10, 100));
  harness.finishSuccessfulCommit();

  SectionHarness replay;
  ASSERT_TRUE(replay.section.loadSectionFile(replay.spec));
  replay.begin();
  EXPECT_FALSE(replay.section.buildSomeMore(1));
  EXPECT_FALSE(replay.section.lastBuildStoppedByCardError());
  EXPECT_EQ(replay.section.pageCount, 0);
  EXPECT_FALSE(Storage.exists(replay.section.filePath.c_str()));
}

TEST_F(SectionPersistenceTest, FullCardKeepsTheOlderPartial) {
  SectionHarness harness;
  harness.begin({{"chapter", 0}});
  harness.appendPages(5);
  ASSERT_TRUE(harness.commit(kPartialVersion, 10, 100));
  harness.finishSuccessfulCommit();
  const std::vector<uint8_t> partial = Storage.bytes(harness.section.filePath);

  // The extension of those pages stops because the card takes no more bytes.
  SectionHarness replay;
  ASSERT_TRUE(replay.section.loadSectionFile(replay.spec));
  replay.begin();
  replay.appendPages(2);
  Storage.failWritesAt(replay.section.build_->tmpSectionPath, replay.section.file.position());
  EXPECT_EQ(replay.section.onPageComplete(std::make_unique<Page>()), 0U);
  replay.section.build_->pageCompletionFailed = replay.section.build_->cardWriteFailed = true;
  EXPECT_FALSE(replay.section.buildSomeMore(1));
  EXPECT_TRUE(replay.section.lastBuildStoppedByCardError());
  EXPECT_EQ(replay.section.pageCount, 5);
  ASSERT_TRUE(Storage.exists(replay.section.filePath.c_str()));
  EXPECT_EQ(Storage.bytes(replay.section.filePath), partial);
  EXPECT_NE(replay.section.loadPage(4), nullptr);
}

TEST_F(SectionPersistenceTest, PagesNotWrittenBeforeAReleaseAreNeverCommitted) {
  for (const bool syncFails : {true, false}) {
    Storage.reset();
    SectionHarness harness;
    harness.begin({{"chapter", 0}});
    harness.appendPages(5);
    auto& part = Storage.data(harness.section.build_->tmpSectionPath);
    (syncFails ? part.failSync : part.failClose) = true;
    harness.section.releaseBuildFile();
    part.failSync = part.failClose = false;
    EXPECT_FALSE(harness.section.buildSomeMore(1));
    EXPECT_TRUE(harness.section.lastBuildStoppedByCardError());
    EXPECT_FALSE(harness.section.isPartial());
    EXPECT_FALSE(Storage.exists(harness.section.filePath.c_str()));
    EXPECT_FALSE(Storage.exists(harness.section.binTmpPath().c_str()));
  }
}

TEST_F(SectionPersistenceTest, ReadingAPageNeverMovesWhereTheBuildWrites) {
  SectionHarness harness;
  harness.begin({{"chapter", 0}});
  harness.appendPages(3);
  const std::string part = harness.section.build_->tmpSectionPath;
  const std::vector<uint8_t> before = Storage.bytes(part);
  Storage.data(part).failSeekTo = before.size();
  EXPECT_NE(harness.section.loadPageDuringBuild(0), nullptr);
  Storage.data(part).failSeekTo = std::numeric_limits<size_t>::max();
  harness.appendPages(1);
  const std::vector<uint8_t>& after = Storage.bytes(part);
  ASSERT_GT(after.size(), before.size());
  EXPECT_TRUE(std::equal(before.begin(), before.end(), after.begin()));
}

TEST_F(SectionPersistenceTest, UnzippedChapterIsKeptOnlyWhole) {
  testChapterHtml = "<html><body><p>All of it</p></body></html>";
  const std::string path = "/cache/content/0/0.html";
  const std::vector<uint8_t> whole(testChapterHtml.begin(), testChapterHtml.end());
  // The parser of this suite stops at once: only what startBuild() leaves on the card counts.
  const auto build = [] {
    SectionHarness harness;
    harness.section.startBuild(harness.spec);
  };

  // A file the card does not close cleanly is unzipped again...
  Storage.failCloses = 1;
  build();
  ASSERT_TRUE(Storage.exists(path.c_str()));
  EXPECT_EQ(Storage.bytes(path), whole);

  // ...and is not kept when it never closes.
  Storage.reset();
  Storage.failCloses = 3;
  build();
  EXPECT_FALSE(Storage.exists(path.c_str()));

  // A cut file left by an earlier version is replaced; a whole one is not written again.
  Storage.put(path, std::vector<uint8_t>(whole.begin(), whole.begin() + 20));
  build();
  EXPECT_EQ(Storage.bytes(path), whole);
  Storage.data(path).bytes[0] = '!';
  build();
  EXPECT_EQ(Storage.bytes(path)[0], '!');

  // When the EPUB cannot tell, the unzipped text stays usable.
  testChapterHtml.clear();
  Storage.put(path, {1, 2, 3});
  build();
  EXPECT_TRUE(Storage.exists(path.c_str()));
}

TEST_F(SectionPersistenceTest, UnreadableStylesAreParsedAgainAtTheNextOpening) {
  testChapterHtml = "<html/>";
  const std::string rules = "/cache/css_rules.cache";
  SectionHarness harness;
  harness.epub.cssParser = std::make_unique<CssParser>("/cache");
  harness.spec.embeddedStyle = true;
  ASSERT_TRUE(harness.epub.cssParser->saveToCache());
  ASSERT_TRUE(Storage.exists(rules.c_str()));
  harness.section.startBuild(harness.spec);
  EXPECT_TRUE(Storage.exists(rules.c_str()));

  // The header reads, the rules do not.
  Storage.failReadsAfter(rules, Storage.reads(rules) + 3);
  harness.section.startBuild(harness.spec);
  EXPECT_FALSE(Storage.exists(rules.c_str()));
}

TEST_F(SectionPersistenceTest, PartialCommitFiltersFutureAnchorsAndFallsBackBeyondTheLivePrefix) {
  SectionHarness harness;
  harness.begin({{"chapter", 0}, {"boundary", 64}, {"future", 65}});
  harness.appendPages(65);
  ASSERT_TRUE(harness.commit(kPartialVersion, 12345, 67890));
  harness.finishSuccessfulCommit();

  Section reopened(harness.epub, 0, harness.renderer);
  ASSERT_TRUE(reopened.loadSectionFile(harness.spec));
  ASSERT_TRUE(reopened.isPartial());
  EXPECT_EQ(reopened.pageCount, 65);
  EXPECT_EQ(reopened.findAnchor("boundary"), 64);
  EXPECT_EQ(reopened.findAnchor("future"), std::nullopt);

  auto replay = makeUniqueNoThrow<Section::BuildContext>();
  ASSERT_NE(replay, nullptr);
  for (size_t i = 0; i < 10; ++i) {
    ASSERT_EQ(replay->pageIndex.prepareAppend(), SectionPageIndex::PrepareResult::Ready);
    replay->pageIndex.appendPrepared({static_cast<uint32_t>(1000 + i), static_cast<uint16_t>(i * 3U),
                                      static_cast<uint16_t>(i * 5U), static_cast<uint32_t>(i * 17U),
                                      static_cast<uint32_t>(i * 13U)});
  }
  reopened.build_ = std::move(replay);
  reopened.builtPageCount_ = 10;

  EXPECT_EQ(reopened.getVisibleTextOffsetForPage(9), 153U);
  EXPECT_EQ(reopened.getVisibleTextOffsetForPage(64), 1088U);
  EXPECT_EQ(reopened.getPageForVisibleTextOffset(1088), 64);
  EXPECT_EQ(reopened.getParagraphIndexForPage(64), 192);
}

TEST_F(SectionPersistenceTest, FailedCommitKeepsThePreviousReadableCache) {
  SectionHarness baseline;
  baseline.begin({{"chapter", 0}});
  baseline.appendPages(2);
  ASSERT_TRUE(baseline.commit(kFullVersion));
  baseline.finishSuccessfulCommit();
  const std::vector<uint8_t> previous = Storage.bytes(baseline.section.filePath);

  SectionHarness replacement;
  replacement.begin({{"chapter", 0}});
  replacement.appendPages(65);
  Storage.failWritesAt(replacement.section.build_->tmpSectionPath, replacement.section.file.position() + 4);
  EXPECT_FALSE(replacement.commit(kFullVersion));
  EXPECT_FALSE(Storage.exists(replacement.section.build_->tmpSectionPath.c_str()));
  ASSERT_TRUE(Storage.exists(replacement.section.filePath.c_str()));
  EXPECT_EQ(Storage.bytes(replacement.section.filePath), previous);
  replacement.section.build_.reset();
}

TEST_F(SectionPersistenceTest, RejectsCachesFromPreviousLayoutRevisions) {
  for (const uint8_t staleVersion : {uint8_t{114},
                                     uint8_t{0xE3},
                                     uint8_t{113},
                                     uint8_t{0xE2},
                                     uint8_t{112},
                                     uint8_t{0xE1},
                                     uint8_t{111},
                                     uint8_t{0xE0},
                                     uint8_t{110},
                                     uint8_t{0xDF},
                                     uint8_t{109},
                                     uint8_t{0xDE},
                                     uint8_t{108},
                                     uint8_t{0xDD},
                                     uint8_t{107},
                                     uint8_t{0xDC},
                                     uint8_t{106},
                                     uint8_t{0xDB},
                                     uint8_t{105},
                                     uint8_t{0xDA},
                                     uint8_t{103},
                                     uint8_t{0xD8},
                                     uint8_t{102},
                                     uint8_t{0xD7},
                                     uint8_t{101},
                                     uint8_t{0xD6},
                                     uint8_t{104},
                                     uint8_t{0xD9},
                                     kPreRoundingFullVersion,
                                     kPreRoundingPartialVersion,
                                     kStablePageFullVersion,
                                     kStablePagePartialVersion,
                                     kPreDropCapFullVersion,
                                     kPreDropCapPartialVersion,
                                     uint8_t{97},
                                     uint8_t{0xD2},
                                     uint8_t{96},
                                     uint8_t{0xD1},
                                     uint8_t{95},
                                     uint8_t{0xD0},
                                     kPreImageAlignmentFullVersion,
                                     kPreImageAlignmentPartialVersion,
                                     kPreFieldsetFullVersion,
                                     kPreFieldsetPartialVersion,
                                     kS3BitmapFullVersion,
                                     kS3BitmapPartialVersion,
                                     kC3BitmapFullVersion,
                                     kC3BitmapPartialVersion,
                                     kPreviousFullVersion,
                                     kPreviousPartialVersion,
                                     kParagraphSpacingFullVersion,
                                     kParagraphSpacingPartialVersion,
                                     kBorderSuppressionFullVersion,
                                     kBorderSuppressionPartialVersion,
                                     kOlderFullVersion,
                                     kOlderPartialVersion,
                                     kEarlierFullVersion,
                                     kEarlierPartialVersion,
                                     kLastReleaseFullVersion,
                                     kLastReleasePartialVersion,
                                     kPreviousReleasePrepPartialVersion,
                                     uint8_t{77},
                                     uint8_t{0xF3},
                                     uint8_t{80},
                                     uint8_t{0xC1}}) {
    SectionHarness harness;
    harness.begin();
    harness.appendPages(1);
    ASSERT_TRUE(harness.commit(staleVersion, 12345, 67890));
    harness.finishSuccessfulCommit();

    Section reopened(harness.epub, 0, harness.renderer);
    EXPECT_FALSE(reopened.loadSectionFile(harness.spec));
    EXPECT_FALSE(Storage.exists(harness.section.filePath.c_str()));
  }
}
TEST_F(SectionPersistenceTest, PositionLookupBatchesReadsAcrossALongChapter) {
  SectionHarness harness;
  harness.begin();
  harness.appendPages(1025);
  ASSERT_TRUE(harness.commit(kFullVersion));
  harness.finishSuccessfulCommit();
  Section reopened(harness.epub, 0, harness.renderer);
  ASSERT_TRUE(reopened.loadSectionFile(harness.spec));
  const size_t readsBefore = Storage.reads(reopened.filePath);
  const size_t seeksBefore = Storage.seeks(reopened.filePath);
  EXPECT_EQ(reopened.getPageForVisibleTextOffset(1024 * 17), 1024);
  // Five header reads plus ceil(1025/32) batches, and just three seeks.
  EXPECT_LE(Storage.reads(reopened.filePath) - readsBefore, 38U);
  EXPECT_LE(Storage.seeks(reopened.filePath) - seeksBefore, 3U);
}

TEST_F(SectionPersistenceTest, PositionLookupPreservesFirstAndLastDuplicateAcrossBatchBoundary) {
  SectionHarness harness;
  harness.begin();
  for (size_t i = 0; i < 66; ++i) {
    ASSERT_EQ(harness.section.build_->pageIndex.prepareAppend(), SectionPageIndex::PrepareResult::Ready);
    const uint32_t position = harness.section.onPageComplete(std::make_unique<Page>());
    const uint32_t offset = i < 31 ? 0 : (i <= 64 ? 100 : 200);
    harness.section.build_->pageIndex.appendPrepared({position, 0, 0, offset});
  }
  ASSERT_TRUE(harness.commit(kFullVersion));
  harness.finishSuccessfulCommit();
  Section reopened(harness.epub, 0, harness.renderer);
  ASSERT_TRUE(reopened.loadSectionFile(harness.spec));
  EXPECT_EQ(reopened.getPageForVisibleTextOffset(0, true), 0);
  EXPECT_EQ(reopened.getPageForVisibleTextOffset(0), 30);
  EXPECT_EQ(reopened.getPageForVisibleTextOffset(100, true), 31);
  EXPECT_EQ(reopened.getPageForVisibleTextOffset(100), 64);
  EXPECT_EQ(reopened.getPageForVisibleTextOffset(150, true), 64);
  EXPECT_EQ(reopened.getPageForVisibleTextOffset(999), 65);
}

TEST_F(SectionPersistenceTest, PartialPositionLookupRejectsOffsetsBeyondCommittedPages) {
  SectionHarness harness;
  harness.begin();
  harness.appendPages(65);
  ASSERT_TRUE(harness.commit(kPartialVersion, 12345, 67890));
  harness.finishSuccessfulCommit();
  Section reopened(harness.epub, 0, harness.renderer);
  ASSERT_TRUE(reopened.loadSectionFile(harness.spec));
  EXPECT_EQ(reopened.getPageForVisibleTextOffset(1088), 64);
  EXPECT_EQ(reopened.getPageForVisibleTextOffset(1089), std::nullopt);
  EXPECT_EQ(reopened.getPageForVisibleTextOffset(1089, true), std::nullopt);
}

}  // namespace

TEST_F(SectionPersistenceTest, SyncLookupsUseTheSelectedRenderModesCache) {
  const EpubRenderMode modes[] = {EpubRenderMode::OrbitInkDefault, EpubRenderMode::Balanced, EpubRenderMode::Light};
  for (int i = 0; i < 3; ++i) {
    SectionHarness harness(modes[i]);
    harness.spec.renderMode = modes[i];
    harness.begin();
    harness.appendPages(i + 2);
    ASSERT_TRUE(harness.commit(kFullVersion));
    harness.finishSuccessfulCommit();
  }
  Epub epub{"/books/test.epub", "/cache"};
  GfxRenderer renderer;
  for (int i = 0; i < 3; ++i) {
    Section section(epub, 0, renderer, sectionCacheSuffixForRenderMode(modes[i]));
    EXPECT_EQ(section.getCachedPageCount(), i + 2);
    EXPECT_EQ(section.getPageForParagraphIndex((i + 1) * 3), i + 1);
  }
}

TEST_F(SectionPersistenceTest, RuledLayoutInvalidatesCompleteAndSuspendedSections) {
  for (const auto version : {kFullVersion, kPartialVersion}) {
    Storage.reset();
    SectionHarness harness;
    harness.spec.ruled = true;
    harness.begin();
    harness.appendPages(1);
    ASSERT_TRUE(harness.commit(version, version == kPartialVersion ? 100 : 0, 200));
    harness.finishSuccessfulCommit();
    {
      Section same(harness.epub, 0, harness.renderer);
      EXPECT_TRUE(same.loadSectionFile(harness.spec));
    }
    harness.spec.ruled = false;
    Section changed(harness.epub, 0, harness.renderer);
    EXPECT_FALSE(changed.loadSectionFile(harness.spec));
  }
}

TEST_F(SectionPersistenceTest, ChangedPatternsInvalidateCompleteAndPartialSections) {
  for (const auto version : {kFullVersion, kPartialVersion}) {
    Storage.reset();
    testTocEntries.clear();
    testHyphenationIdentity = 41;
    SectionHarness harness;
    harness.begin();
    harness.appendPages(1);
    ASSERT_TRUE(harness.commit(version, version == kPartialVersion ? 100 : 0, 200));
    harness.finishSuccessfulCommit();
    testHyphenationIdentity = 42;
    Section reopened(harness.epub, 0, harness.renderer);
    EXPECT_FALSE(reopened.loadSectionFile(harness.spec));
  }
}

// CrossInk 6c92c78 changed justified word spaces: complete and suspended pages that can be
// justified (book style on, Justify or Book's Style alignment) are laid out again; left-aligned
// pages without book style keep their cache.
TEST_F(SectionPersistenceTest, JustificationSpacingRejectsOnlyPotentiallyJustifiedOldPages) {
  for (const auto version : {kFullVersion, kPartialVersion}) {
    for (const bool embeddedStyle : {false, true}) {
      for (const auto alignment : {CssTextAlign::Left, CssTextAlign::Justify, CssTextAlign::None}) {
        SCOPED_TRACE(testing::Message() << int(version) << " style " << embeddedStyle << " align " << int(alignment));
        Storage.reset();
        testTocEntries.clear();
        testHyphenationIdentity = 41;
        SectionHarness harness(EpubRenderMode::Light);
        harness.spec.renderMode = EpubRenderMode::Light;
        harness.spec.embeddedStyle = embeddedStyle;
        harness.spec.paragraphAlignment = static_cast<uint8_t>(alignment);
        harness.begin();
        harness.appendPages(1);
        ASSERT_TRUE(harness.commit(version, version == kPartialVersion ? 100 : 0, 200));
        harness.finishSuccessfulCommit();
        Section current(harness.epub, 0, harness.renderer, sectionCacheSuffixForRenderMode(EpubRenderMode::Light));
        ASSERT_TRUE(current.loadSectionFile(harness.spec));

        auto bytes = Storage.bytes(harness.section.filePath);
        constexpr size_t offset = sizeof(uint32_t) + 2 * sizeof(uint8_t) + sizeof(int) + sizeof(float) +
                                  3 * sizeof(bool) + 2 * sizeof(uint16_t);
        uint32_t identity = 0;
        ASSERT_GE(bytes.size(), offset + sizeof(identity));
        memcpy(&identity, bytes.data() + offset, sizeof(identity));
        const bool justifiable = embeddedStyle || alignment != CssTextAlign::Left;
        // The identity written before the change.
        const uint32_t oldIdentity = identity ^ (justifiable ? 0x4A535431u : 0u);
        memcpy(bytes.data() + offset, &oldIdentity, sizeof(oldIdentity));
        Storage.put(harness.section.filePath, bytes);
        Section reopened(harness.epub, 0, harness.renderer, sectionCacheSuffixForRenderMode(EpubRenderMode::Light));
        EXPECT_EQ(reopened.loadSectionFile(harness.spec), !justifiable);
      }
    }
  }
}

TEST_F(SectionPersistenceTest, PatternChangesDoNotInvalidateDisabledHyphenation) {
  SectionHarness harness;
  harness.spec.hyphenationEnabled = false;
  harness.begin();
  harness.appendPages(1);
  ASSERT_TRUE(harness.commit(kFullVersion));
  harness.finishSuccessfulCommit();
  testHyphenationIdentity = 99;
  Section reopened(harness.epub, 0, harness.renderer);
  EXPECT_TRUE(reopened.loadSectionFile(harness.spec));
}

TEST_F(SectionPersistenceTest, CharacterSpacingInvalidatesCompleteAndPartialSections) {
  for (const auto version : {kFullVersion, kPartialVersion}) {
    Storage.reset();
    testTocEntries.clear();
    SectionHarness harness;
    harness.spec.characterSpacing = -5;
    harness.begin();
    harness.appendPages(1);
    ASSERT_TRUE(harness.commit(version, version == kPartialVersion ? 100 : 0, 200));
    harness.finishSuccessfulCommit();
    Section reopened(harness.epub, 0, harness.renderer);
    EXPECT_TRUE(reopened.loadSectionFile(harness.spec));
    harness.spec.characterSpacing = 5;
    EXPECT_FALSE(reopened.loadSectionFile(harness.spec));
  }
}

TEST_F(SectionPersistenceTest, ParagraphPositionMatchesLegacyWalkAcrossChunks) {
  SectionHarness harness;
  harness.begin();
  // A long paragraph crosses both 64-entry chunk boundaries.
  for (uint16_t i = 0; i < 150; ++i) {
    ASSERT_EQ(harness.section.build_->pageIndex.prepareAppend(), SectionPageIndex::PrepareResult::Ready);
    const auto offset = harness.section.onPageComplete(std::make_unique<Page>());
    harness.section.build_->pageIndex.appendPrepared({offset,
                                                      static_cast<uint16_t>(i < 2     ? 1
                                                                            : i < 140 ? 7
                                                                                      : 9),
                                                      0, i});
  }
  ASSERT_TRUE(harness.commit(kFullVersion));
  harness.finishSuccessfulCommit();
  Section reopened(harness.epub, 0, harness.renderer);
  ASSERT_TRUE(reopened.loadSectionFile(harness.spec));
  const auto before = Storage.reads(reopened.filePath);
  const auto position = reopened.getParagraphPositionForPage(90);
  ASSERT_TRUE(position);
  EXPECT_EQ(position->index, 7);
  EXPECT_EQ(position->offset, 88);
  EXPECT_EQ(position->span, 138);
  EXPECT_LE(Storage.reads(reopened.filePath) - before, 6u);
  for (uint16_t page : {0, 1, 2, 63, 64, 90, 127, 128, 139, 140, 149}) {
    const auto index = reopened.getParagraphIndexForPage(page);
    ASSERT_TRUE(index);
    uint16_t start = page, end = page + 1;
    while (start > 0 && reopened.getParagraphIndexForPage(start - 1) == index) --start;
    while (end < reopened.pageCount && reopened.getParagraphIndexForPage(end) == index) ++end;
    const auto actual = reopened.getParagraphPositionForPage(page);
    ASSERT_TRUE(actual);
    EXPECT_EQ(actual->index, *index);
    EXPECT_EQ(actual->offset, page - start);
    EXPECT_EQ(actual->span, end - start);
  }
  EXPECT_FALSE(reopened.getParagraphPositionForPage(150));
}

TEST_F(SectionPersistenceTest, ParagraphPositionUsesLivePrefixAndRejectsInvalidDiskTable) {
  SectionHarness harness;
  harness.begin();
  const size_t headerSize = harness.section.file.position();
  harness.appendPages(5);
  ASSERT_TRUE(harness.commit(kPartialVersion, 100, 200));
  harness.finishSuccessfulCommit();
  Section reopened(harness.epub, 0, harness.renderer);
  ASSERT_TRUE(reopened.loadSectionFile(harness.spec));
  auto replay = makeUniqueNoThrow<Section::BuildContext>();
  for (uint16_t i = 0; i < 3; ++i) {
    ASSERT_EQ(replay->pageIndex.prepareAppend(), SectionPageIndex::PrepareResult::Ready);
    replay->pageIndex.appendPrepared({100u + i, 9, 0, 0});
  }
  reopened.build_ = std::move(replay);
  // Disk page 3 is also paragraph 9, but page 4 is paragraph 12.
  const auto position = reopened.getParagraphPositionForPage(1);
  ASSERT_TRUE(position);
  EXPECT_EQ(position->index, 9);
  EXPECT_EQ(position->offset, 1);
  EXPECT_EQ(position->span, 4);
  const auto diskPosition = reopened.getParagraphPositionForPage(3);
  ASSERT_TRUE(diskPosition);
  EXPECT_EQ(diskPosition->offset, 3);
  EXPECT_EQ(diskPosition->span, 4);
  reopened.build_.reset();
  auto bytes = Storage.bytes(reopened.filePath);
  const uint32_t invalid = UINT32_MAX;
  memcpy(bytes.data() + headerSize - 3 * sizeof(uint32_t), &invalid, sizeof(invalid));
  Storage.put(reopened.filePath, bytes);
  EXPECT_FALSE(reopened.getParagraphPositionForPage(1));
}

TEST_F(SectionPersistenceTest, PublisherFaceStateSurvivesCompleteAndPartialCommits) {
  for (const uint8_t version : {kFullVersion, kPartialVersion}) {
    Storage.reset();
    testTocEntries.clear();
    SectionHarness harness;
    harness.spec.publisherFonts = PublisherFonts::Accents;
    harness.begin();
    harness.renderer.publisherUsage = 1;
    harness.renderer.publisherSignature = 1111;
    harness.appendPages(1);
    const auto firstPageSignature = harness.section.layoutSignature();
    harness.renderer.publisherUsage = 3;
    harness.renderer.publisherSignature = 1234;
    harness.appendPages(1);
    EXPECT_NE(harness.section.layoutSignature(), firstPageSignature);
    // Closing the font provider before a suspended commit cannot erase page requirements.
    harness.renderer.publisherUsage = 0;
    harness.renderer.publisherSignature = 0;
    ASSERT_TRUE(harness.commit(version, 10, 100));
    harness.finishSuccessfulCommit();
    harness.renderer.publisherSignature = 1234;
    Section reopened(harness.epub, 0, harness.renderer);
    ASSERT_TRUE(reopened.loadSectionFile(harness.spec));
    EXPECT_EQ(harness.renderer.restoredPublisherUsage, 3u);
    EXPECT_EQ(reopened.layoutSignature(), harness.section.layoutSignature());
    EXPECT_NE(reopened.layoutSignature(), readerRenderSpecSignature(harness.spec));
    EXPECT_EQ(reopened.isPartial(), version == kPartialVersion);
    harness.renderer.publisherSignature = 5678;
    EXPECT_FALSE(reopened.loadSectionFile(harness.spec));
  }
}

TEST_F(SectionPersistenceTest, ContentsSelectsLatestSubchapterAcrossAnchorBatches) {
  SectionHarness h;
  std::vector<std::pair<std::string, uint16_t>> anchors;
  for (int i = 0; i < 70; ++i) {
    BookMetadataCache::TocEntry entry{};
    entry.spineIndex = 0;
    entry.anchor = "chapter" + std::to_string(i);
    anchors.emplace_back(entry.anchor, i);
    testTocEntries.push_back(entry);
  }
  h.begin(anchors);
  EXPECT_EQ(h.section.getTocIndexForPage(65), 65);
  h.appendPages(70);
  ASSERT_TRUE(h.commit(kFullVersion));
  h.finishSuccessfulCommit();
  EXPECT_EQ(h.section.getTocIndexForPage(65), 65);
  EXPECT_EQ(h.section.getTocIndexForPage(0), 0);
  EXPECT_EQ(h.section.getTocIndexForPage(100), 69);
}

TEST_F(SectionPersistenceTest, ReferenceCoordinatesSurviveCompletePartialAndLiveReplay) {
  for (const uint8_t version : {kFullVersion, kPartialVersion}) {
    Storage.reset();
    SectionHarness harness;
    harness.begin();
    harness.appendPages(65);
    harness.section.build_->parser->referenceTextOffset = 1000;
    uint32_t textLength = 0;
    EXPECT_EQ(harness.section.getReferenceTextOffsetForPage(64, textLength), 64U * 13U);
    EXPECT_EQ(textLength, 0U);
    ASSERT_TRUE(harness.commit(version, 100, 200));
    harness.finishSuccessfulCommit();
    Section reopened(harness.epub, 0, harness.renderer);
    ASSERT_TRUE(reopened.loadSectionFile(harness.spec));
    EXPECT_EQ(reopened.getReferenceTextOffsetForPage(64, textLength), 64U * 13U);
    EXPECT_EQ(textLength, version == kFullVersion ? 1000U : 0U);
    EXPECT_FALSE(reopened.getReferenceTextOffsetForPage(65, textLength));
    EXPECT_EQ(reopened.getVisibleTextOffsetForPage(64), 64U * 17U);
  }
}

#if defined(ORBITINK_SECTION_PAGE_TABLE_HOST_TEST)
TEST_F(SectionPersistenceTest, PageTableServesTheFilesOffsetsAndFollowsTheFile) {
  SectionHarness harness;
  harness.begin();
  harness.appendPages(65);
  harness.section.build_->parser->referenceTextOffset = 1000;
  ASSERT_TRUE(harness.commit(kFullVersion));
  harness.finishSuccessfulCommit();

  Section reopened(harness.epub, 0, harness.renderer);
  ASSERT_TRUE(reopened.loadSectionFile(harness.spec));
  const int pages[] = {0, 1, 63, 64};

  // Per-page reads from the file, as on a board without PSRAM.
  reopened.pageTable_.unavailable = true;
  std::vector<PageTextOffsets> fromFile;
  for (const int page : pages) {
    const auto loaded = reopened.loadPage(page);
    ASSERT_NE(loaded, nullptr);
    fromFile.push_back(loaded->textOffsets);
  }
  EXPECT_FALSE(reopened.pageTableUsable());
  EXPECT_EQ(fromFile[3].visible, 64U * 17U);
  EXPECT_EQ(fromFile[3].reference, 64U * 13U);
  EXPECT_EQ(fromFile[3].referenceTextLength, 1000U);

  // The first load reads the tables; every load then matches the file's values.
  reopened.dropPageTable();
  for (int pass = 0; pass < 2; ++pass) {
    for (size_t i = 0; i < fromFile.size(); ++i) {
      const auto loaded = reopened.loadPage(pages[i]);
      ASSERT_NE(loaded, nullptr);
      EXPECT_TRUE(reopened.pageTableUsable());
      EXPECT_EQ(loaded->textOffsets.visible, fromFile[i].visible);
      EXPECT_EQ(loaded->textOffsets.reference, fromFile[i].reference);
      EXPECT_EQ(loaded->textOffsets.referenceTextLength, fromFile[i].referenceTextLength);
      EXPECT_EQ(loaded->textOffsets.hasVisible, fromFile[i].hasVisible);
      EXPECT_EQ(loaded->textOffsets.hasReference, fromFile[i].hasReference);
    }
  }
  EXPECT_EQ(reopened.loadPage(65), nullptr);

  // Reloading the header, clearing the cache and starting a build all drop the table.
  ASSERT_TRUE(reopened.loadSectionFile(harness.spec));
  EXPECT_FALSE(reopened.pageTableUsable());
  ASSERT_NE(reopened.loadPage(0), nullptr);
  EXPECT_TRUE(reopened.pageTableUsable());

  // Another build replaces the file under this object: the size no longer matches,
  // so the table is dropped and the load goes back to the file.
  SectionHarness shorter;
  shorter.begin();
  shorter.appendPages(3);
  ASSERT_TRUE(shorter.commit(kFullVersion));
  shorter.finishSuccessfulCommit();
  EXPECT_NE(reopened.loadPage(0), nullptr);
  EXPECT_FALSE(reopened.pageTableUsable());

  EXPECT_TRUE(reopened.clearCache());
  EXPECT_FALSE(reopened.pageTableUsable());
  EXPECT_EQ(reopened.loadPage(0), nullptr);
}

TEST_F(SectionPersistenceTest, PageTableIsNotUsedForPartialOrBuildingSections) {
  SectionHarness harness;
  harness.begin();
  harness.appendPages(65);
  ASSERT_TRUE(harness.commit(kPartialVersion, 100, 200));
  harness.finishSuccessfulCommit();

  Section reopened(harness.epub, 0, harness.renderer);
  ASSERT_TRUE(reopened.loadSectionFile(harness.spec));
  ASSERT_TRUE(reopened.isPartial());
  const auto loaded = reopened.loadPage(64);
  ASSERT_NE(loaded, nullptr);
  EXPECT_EQ(loaded->textOffsets.visible, 64U * 17U);
  EXPECT_EQ(loaded->textOffsets.referenceTextLength, 0U);
  EXPECT_FALSE(reopened.pageTableUsable());
  EXPECT_EQ(reopened.pageTable_.entries, nullptr);
}
#endif

TEST_F(SectionPersistenceTest, PreviousReferenceLessCachesAreRejected) {
  for (const uint8_t version : {uint8_t{98}, uint8_t{0xD3}}) {
    Storage.reset();
    SectionHarness harness;
    harness.begin();
    harness.appendPages(2);
    ASSERT_TRUE(harness.commit(version));
    harness.finishSuccessfulCommit();
    Section reopened(harness.epub, 0, harness.renderer);
    EXPECT_FALSE(reopened.loadSectionFile(harness.spec));
  }
}
