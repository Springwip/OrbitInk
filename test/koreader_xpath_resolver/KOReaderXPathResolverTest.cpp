#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "BookOrbitWebPositions.h"
#include "ChapterXPathResolver.h"
#include "CrenginePositions.h"
#include "KOReaderXPath.h"
#include "ProgressMapper.h"
#include "XmlParserUtils.h"

namespace {
std::shared_ptr<Epub> epubWith(std::string xhtml) {
  std::vector<std::string> spine;
  spine.push_back(std::move(xhtml));
  return std::make_shared<Epub>(std::move(spine));
}

constexpr char kNestedFixture[] = R"(<?xml version="1.0" encoding="UTF-8"?>
<html xmlns="http://www.w3.org/1999/xhtml"><body><div><section><p>Alpha bravo</p><p>Second <em>nested</em> tail</p></section></div></body></html>)";
constexpr char kNonVisibleInlineFixture[] =
    R"(<html><body><p><RP><span>hidden</span></RP>Visible text</p></body></html>)";
constexpr char kCommentBoundaryFixture[] = R"(<html><body><p>before<!--comment-->after</p></body></html>)";
constexpr char kProcessingInstructionBoundaryFixture[] = R"(<html><body><p>before<?marker?>after</p></body></html>)";
constexpr char kCdataBoundaryFixture[] = R"(<html><body><p>before<![CDATA[middle]]>after</p></body></html>)";
constexpr char kHiddenCdataFixture[] = R"(<html><body><p>before<rp><![CDATA[hidden]]></rp>after</p></body></html>)";
}  // namespace

namespace {
class KOReaderLongChapter : public testing::Test {
 protected:
  void SetUp() override {
    ASSERT_EQ(XmlTestHeap::live, 0u);
    XmlTestHeap::peak = 0;
    XmlTestHeap::limit = SIZE_MAX;
    std::string xhtml = "<?xml version='1.0'?><!DOCTYPE html><html><body><section>";
    for (int paragraph = 1; paragraph <= 480; ++paragraph) {
      xhtml += "<p><b>[P &#183; " + std::to_string(paragraph) + "]</b> " + std::string(450, 'a') + "</p>\n";
      if (paragraph < 472) lateOffset += 450 + 1 + 1 + 6 + std::to_string(paragraph).size();
    }
    xhtml += "</section></body></html>";
    epub = epubWith(std::move(xhtml));
  }
  void TearDown() override {
    EXPECT_EQ(XmlTestHeap::live, 0u);
    XmlTestHeap::limit = SIZE_MAX;
  }
  std::shared_ptr<Epub> epub;
  uint32_t lateOffset = 0;
};
}  // namespace

TEST_F(KOReaderLongChapter, PreservesLateWrapperAndInlineAnchorWithLimitedParserHeap) {
  XmlTestHeap::limit = 16 * 1024;
  CrossPointPosition position{0, 471, 480};
  position.hasVisibleTextOffset = true;
  position.visibleTextOffset = lateOffset + 3;
  const auto mapped = ProgressMapper::toKOReader(epub, position);
  EXPECT_TRUE(mapped.valid);
  EXPECT_EQ(mapped.xpath, "/body/DocFragment[1]/body/section[1]/p[472]/b[1]/text()[1].3");
}

TEST_F(KOReaderLongChapter, ReleasesCountingParserBeforeProgressResolution) {
  XmlTestHeap::limit = 16 * 1024;
  const auto xpath = ChapterXPathResolver::findXPathForProgress(epub, 0, 0.98f);
  EXPECT_FALSE(xpath.empty()) << "Expat peak: " << XmlTestHeap::peak;
  EXPECT_NE(xpath.find("/section[1]/p["), std::string::npos);
}

TEST_F(KOReaderLongChapter, RejectsPositionWhenParserRunsOutOfMemory) {
  XmlTestHeap::limit = 0;
  CrossPointPosition position{0, 471, 480};
  position.hasVisibleTextOffset = true;
  position.visibleTextOffset = lateOffset;
  position.hasParagraphIndex = true;
  position.paragraphIndex = 472;
  const auto mapped = ProgressMapper::toKOReader(epub, position);
  EXPECT_FALSE(mapped.valid);
  EXPECT_TRUE(mapped.xpath.empty());
  EXPECT_FALSE(mapped.needsReoptimization);
}

TEST_F(KOReaderLongChapter, RejectsUnreadableChapterInsteadOfGuessingParagraph) {
  epub->failRead = true;
  const auto mapped = ProgressMapper::toKOReader(epub, {0, 471, 480});
  EXPECT_FALSE(mapped.valid);
  EXPECT_TRUE(mapped.xpath.empty());
}

TEST_F(KOReaderLongChapter, RejectsUnreadableRemoteChapterInsteadOfGuessingPercentage) {
  epub->failRead = true;
  const auto mapped =
      ProgressMapper::toCrossPoint(epub, {"/body/DocFragment[1]/body/section[1]/p[472]/text()[1].1", 0.98f}, 0, 480);
  EXPECT_FALSE(mapped.valid);
}

TEST_F(KOReaderLongChapter, PreservesPercentageFallbackForMissingAnchorInReadableChapter) {
  const auto mapped =
      ProgressMapper::toCrossPoint(epub, {"/body/DocFragment[1]/body/section[1]/p[999]/text()[1].1", 0.5f}, 0, 480);
  EXPECT_TRUE(mapped.valid);
  const auto percentageOnly = ProgressMapper::toCrossPoint(epub, {"", 0.5f}, 0, 480);
  EXPECT_EQ(mapped.pageNumber, percentageOnly.pageNumber);
}

TEST_F(KOReaderLongChapter, PreservesReoptimizationReasonForMissingSourceMap) {
  epub->sourceMapRequired = true;
  const auto mapped = ProgressMapper::toKOReader(epub, {0, 471, 480}, PositionCoordinateSpace::SourceDocument);
  EXPECT_FALSE(mapped.valid);
  EXPECT_TRUE(mapped.xpath.empty());
  EXPECT_TRUE(mapped.needsReoptimization);
}

TEST(KOReaderXPathResolver, AcceptsPlainAndIndexedBodiesFromSync) {
  for (const auto* root : {"/body", "/body[1]"}) {
    for (const auto* body : {"/body", "/body[1]"}) {
      auto xpath = std::string(root) + "/DocFragment[2]" + body + "/div[1]/p[3]/text()[1].4";
      normalizeEpubBodies(xpath);
      EXPECT_EQ(xpath, "/body/DocFragment[2]/body/div[1]/p[3]/text()[1].4");
    }
  }
  // Only the two unique bodies lose their index; other paths and indices stay as they are.
  for (const auto* untouched : {"", "/body[2]/DocFragment[1]/body[1]/p[1]", "/body/DocFragment[3]/body[2]/p[1]",
                                "/body/DocFragment[3]", "/body[1]", "/html/body[1]/DocFragment[1]/body[1]"}) {
    std::string xpath = untouched;
    normalizeEpubBodies(xpath);
    EXPECT_EQ(xpath, untouched);
  }
  std::string chapterStart = "/body[1]/DocFragment[12]/body[1].0";
  normalizeEpubBodies(chapterStart);
  EXPECT_EQ(chapterStart, "/body/DocFragment[12]/body.0");
}

TEST(KOReaderXPathResolver, LocatesHighlightsWithIndexedBodies) {
  int spine = -1;
  uint16_t paragraph = 0;
  ASSERT_TRUE(ProgressMapper::parseXPointerLocation("/body[1]/DocFragment[8]/body[1]/div[2]/p[4]/text()[1].96", spine,
                                                    paragraph));
  EXPECT_EQ(spine, 7);
  EXPECT_EQ(paragraph, 4);
  ASSERT_TRUE(
      ProgressMapper::parseXPointerLocation("/body/DocFragment[8]/body/div[2]/p[4]/text()[1].96", spine, paragraph));
  EXPECT_EQ(spine, 7);
  EXPECT_EQ(paragraph, 4);
}

TEST_F(KOReaderLongChapter, IndexedBodiesResolveToTheSamePageAsPlainOnes) {
  const auto plain =
      ProgressMapper::toCrossPoint(epub, {"/body/DocFragment[1]/body/section[1]/p[472]/text()[1].1", 0.98f}, 0, 480);
  const auto indexed = ProgressMapper::toCrossPoint(
      epub, {"/body[1]/DocFragment[1]/body[1]/section[1]/p[472]/text()[1].1", 0.98f}, 0, 480);
  EXPECT_TRUE(indexed.valid);
  EXPECT_EQ(indexed.spineIndex, plain.spineIndex);
  EXPECT_EQ(indexed.pageNumber, plain.pageNumber);
  EXPECT_EQ(indexed.hasParagraphIndex, plain.hasParagraphIndex);
  EXPECT_EQ(indexed.paragraphIndex, plain.paragraphIndex);
  // A wrong percentage must not matter: the indexed XPointer is what places the page.
  const auto misleading = ProgressMapper::toCrossPoint(
      epub, {"/body[1]/DocFragment[1]/body[1]/section[1]/p[472]/text()[1].1", 0.10f}, 0, 480);
  EXPECT_EQ(misleading.pageNumber, plain.pageNumber);
}

TEST_F(KOReaderLongChapter, ChapterStartWithZeroOffsetOpensTheFirstPage) {
  for (const auto* xpath :
       {"/body/DocFragment[1]/body.0", "/body[1]/DocFragment[1]/body[1].0", "/body/DocFragment[1]/body"}) {
    // The percentage points near the chapter's end; the chapter-start position wins.
    const auto position = ProgressMapper::toCrossPoint(epub, {xpath, 0.9f}, 0, 480);
    EXPECT_EQ(position.spineIndex, 0) << xpath;
    EXPECT_EQ(position.pageNumber, 0) << xpath;
  }
}

// MAP-t: the text offset a kept or pulled XPointer resolves to, counted by hand (visible
// codepoints, no separator between paragraphs): "Alpha bravo" 0-10, "Second " 11-17,
// "nested" 18-23, " tail" 24-28. The reader places the page from this offset.
TEST(KOReaderXPathResolver, RemoteXPointerResolvesToItsVisibleTextOffset) {
  const auto epub = epubWith(kNestedFixture);
  const struct {
    const char* xpath;
    uint32_t offset;
  } cases[] = {{"/body/DocFragment[1]/body/div[1]/section[1]/p[1]/text()[1].6", 6},
               {"/body/DocFragment[1]/body/div[1]/section[1]/p[2]/text()[1].3", 14},
               {"/body/DocFragment[1]/body/div[1]/section[1]/p[2]/text()[2].2", 26},
               {"/body/DocFragment[1]/body/div[1]/section[1]/p[2]/text()[2].4", 28}};
  for (const auto& c : cases) {
    // A misleading percentage: the XPointer alone must place the text.
    const auto position = ProgressMapper::toCrossPoint(epub, {c.xpath, 0.05f}, 0, 10);
    EXPECT_TRUE(position.valid) << c.xpath;
    EXPECT_EQ(position.spineIndex, 0) << c.xpath;
    ASSERT_TRUE(position.hasVisibleTextOffset) << c.xpath;
    EXPECT_EQ(position.visibleTextOffset, c.offset) << c.xpath;
  }
}

// The first step of a path counts the children of <body> only: paragraphs inside an inset or a
// quote before the target are not its siblings. Every position written by the reader must come back.
TEST(KOReaderXPathResolver, PositionsComeBackPastInsetsAndQuotes) {
  std::string html =
      "<html><head><title>t</title></head><body class=\"text\"><div><p>Chapter three</p><p>The start</p></div>";
  size_t visible = 13 + 9;
  for (int i = 1; i <= 12; ++i) {
    html += "<p>" + std::string(40, 'a') + "</p>";
    visible += 40;
    if (i % 4 == 0) {
      html +=
          "<blockquote><p>" + std::string(12, 'b') + "</p><div><p>" + std::string(12, 'c') + "</p></div></blockquote>";
      visible += 24;
    }
  }
  html += "<div><p>The end</p></div></body></html>";
  visible += 7;
  const auto epub = epubWith(html);
  for (uint32_t offset = 1; offset < visible; ++offset) {
    const auto xpath = ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, offset);
    ASSERT_FALSE(xpath.empty()) << offset;
    const auto position = ProgressMapper::toCrossPoint(epub, {xpath, 0.05f}, 0, 10);
    ASSERT_TRUE(position.valid && position.hasVisibleTextOffset) << xpath;
    // A place on a space is written at the next letter.
    ASSERT_GE(position.visibleTextOffset, offset) << xpath;
    ASSERT_LE(position.visibleTextOffset, offset + 1) << xpath;
    ASSERT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, position.visibleTextOffset), xpath);
  }
}

// Every position the reader writes comes back to the same character: line breaks around <head>,
// '>' inside an attribute, CDATA, comments and the start of a page included.
TEST(KOReaderXPathResolver, WrittenPositionsComeBackExactly) {
  const auto epub = epubWith(
      "<?xml version='1.0'?>\n<!DOCTYPE html>\n<html>\n<head>\n<title>t</title>\n</head>\n<body class='x'>\n"
      "<p>First words</p>\n<p>See <img alt=\"a > b / c\" src='x.png'/>the picture</p>\n"
      "<div title='1 > 0'><p>One <em>two</em> three</p><p>A<![CDATA[ <b> ]] & ]]>tail</p></div>\n"
      "<p>before<!-- > -->after</p>\n</body>\n</html>\n");
  constexpr uint32_t visible = 1 + 11 + 1 + 15 + 1 + 13 + 1 + 10 + 4 + 1 + 11;
  for (uint32_t offset = 0; offset < visible; ++offset) {
    const auto xpath = ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, offset);
    ASSERT_FALSE(xpath.empty()) << offset;
    const auto position = ProgressMapper::toCrossPoint(epub, {xpath, 0.05f}, 0, 10);
    ASSERT_TRUE(position.valid && position.hasVisibleTextOffset) << offset << ' ' << xpath;
    // A place on a space is written at the next letter.
    EXPECT_GE(position.visibleTextOffset, offset) << xpath;
    EXPECT_LE(position.visibleTextOffset, offset + 2) << xpath;
    EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, position.visibleTextOffset), xpath);
  }
}

TEST(KOReaderXPathResolver, ResolvesExactOffsetWithFullAncestry) {
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epubWith(kNestedFixture), 0, 6),
            "/body/DocFragment[1]/body/div[1]/section[1]/p[1]/text()[1].6");
}

TEST(KOReaderXPathResolver, PreservesNestedInlineTextNode) {
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epubWith(kNestedFixture), 0, 26),
            "/body/DocFragment[1]/body/div[1]/section[1]/p[2]/text()[2].2");
}

TEST(KOReaderXPathResolver, EmitsDetailedAnchorForOffsetZero) {
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epubWith(kNestedFixture), 0, 0),
            "/body/DocFragment[1]/body/div[1]/section[1]/p[1]/text()[1].0");
}

TEST(KOReaderXPathResolver, IgnoresNestedNonVisibleInlineText) {
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epubWith(kNonVisibleInlineFixture), 0, 0),
            "/body/DocFragment[1]/body/p[1]/text()[1].0");
}

TEST(KOReaderXPathResolver, ResolvesProgressAfterNestedNonVisibleInlineText) {
  EXPECT_EQ(ChapterXPathResolver::findXPathForProgress(epubWith(kNonVisibleInlineFixture), 0, 1.0f),
            "/body/DocFragment[1]/body/p[1]/text()[1].12");
}

TEST(KOReaderXPathResolver, CountsUtf8CodepointsInsteadOfBytes) {
  const auto epub = epubWith(
      "<?xml version=\"1.0\" encoding=\"UTF-8\"?><html><body><p>A\xC3\xA9\xE4\xB8\xAD"
      "B</p></body></html>");
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 3),
            "/body/DocFragment[1]/body/p[1]/text()[1].3");
}

TEST(KOReaderXPathResolver, SplitsTextNodesAroundComments) {
  const auto epub = epubWith(kCommentBoundaryFixture);
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 6),
            "/body/DocFragment[1]/body/p[1]/text()[2].0");
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 7),
            "/body/DocFragment[1]/body/p[1]/text()[2].1");
  EXPECT_TRUE(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 11).empty());
}

TEST(KOReaderXPathResolver, SplitsTextNodesAroundProcessingInstructions) {
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epubWith(kProcessingInstructionBoundaryFixture), 0, 7),
            "/body/DocFragment[1]/body/p[1]/text()[2].1");
}

TEST(KOReaderXPathResolver, SplitsTextNodesAroundCdata) {
  const auto epub = epubWith(kCdataBoundaryFixture);
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 7),
            "/body/DocFragment[1]/body/p[1]/text()[2].1");
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 13),
            "/body/DocFragment[1]/body/p[1]/text()[3].1");
}

TEST(KOReaderXPathResolver, CountsVisibleCdataAndIgnoresHiddenCdata) {
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epubWith(kHiddenCdataFixture), 0, 7),
            "/body/DocFragment[1]/body/p[1]/text()[2].1");
}

TEST(KOReaderXPathResolver, ResolvesDirectBodyTextNode) {
  EXPECT_EQ(
      ChapterXPathResolver::findXPathForVisibleTextOffset(epubWith("<html><body>Direct text</body></html>"), 0, 0),
      "/body/DocFragment[1]/body/text()[1].0");
}

TEST(KOReaderXPathResolver, ReturnsEmptyForUnusableContent) {
  EXPECT_TRUE(ChapterXPathResolver::findXPathForVisibleTextOffset(epubWith(""), 0, 0).empty());
  EXPECT_TRUE(ChapterXPathResolver::findXPathForVisibleTextOffset(epubWith("<html><body><p>broken"), 0, 100).empty());
}

TEST(KOReaderXPathResolver, KeepsParagraphOnlyResolutionUnchanged) {
  EXPECT_EQ(ChapterXPathResolver::findXPathForParagraph(epubWith(kNestedFixture), 0, 2),
            "/body/DocFragment[1]/body/div[1]/section[1]/p[2]");
}

namespace {
// Inky keeps formatting whitespace around a split chapter's mapped children.
constexpr char kSplitFixture[] =
    "<html><body>\n\n <section>\n\n <p>Alpha</p>\n\n <p>Bravo</p>\n\n </section>\n</body></html>";
}  // namespace

TEST(KOReaderXPathResolver, SplitStartSkipsBodyAndContainerWhitespace) {
  const auto epub = epubWith(kSplitFixture);
  for (uint32_t offset = 0; offset <= 6; ++offset) {
    EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, offset, 2),
              "/body/DocFragment[1]/body/section[1]/p[1]/text()[1].0")
        << offset;
  }
  EXPECT_EQ(ChapterXPathResolver::findXPathForProgress(epub, 0, 0.0f, 2),
            "/body/DocFragment[1]/body/section[1]/p[1]/text()[1].0");
}

TEST(KOReaderXPathResolver, SplitInteriorRetainsExactOffset) {
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epubWith(kSplitFixture), 0, 8, 2),
            "/body/DocFragment[1]/body/section[1]/p[1]/text()[1].2");
}

TEST(KOReaderXPathResolver, SplitGapAdvancesToNextChild) {
  const auto epub = epubWith(kSplitFixture);
  for (uint32_t offset = 11; offset <= 14; ++offset) {
    EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, offset, 2),
              "/body/DocFragment[1]/body/section[1]/p[2]/text()[1].0")
        << offset;
  }
}

TEST(KOReaderXPathResolver, SplitEndUsesLastContentCharacter) {
  const auto epub = epubWith(kSplitFixture);
  for (uint32_t offset = 19; offset <= 23; ++offset) {
    EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, offset, 2),
              "/body/DocFragment[1]/body/section[1]/p[2]/text()[1].4")
        << offset;
  }
  EXPECT_EQ(ChapterXPathResolver::findXPathForProgress(epub, 0, 1.0f, 2),
            "/body/DocFragment[1]/body/section[1]/p[2]/text()[1].5");
  EXPECT_TRUE(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 100, 2).empty());
}

TEST(KOReaderXPathResolver, SplitWithoutMappedContentDoesNotInventAnchor) {
  EXPECT_TRUE(ChapterXPathResolver::findXPathForVisibleTextOffset(
                  epubWith("<html><body>\n<section>\n</section></body></html>"), 0, 0, 2)
                  .empty());
}

TEST(KOReaderXPathResolver, SplitDirectChildrenAndNestedInlineText) {
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(
                epubWith("<html><body>\n<p><em>Hello</em></p></body></html>"), 0, 0, 1),
            "/body/DocFragment[1]/body/p[1]/em[1]/text()[1].0");
}

TEST(KOReaderXPathResolver, ResolvesDivSpanTextAfterEmptyParagraph) {
  const auto epub = epubWith("<html><body><p id='anchor'/><div><span>Alpha</span> tail</div>End</body></html>");
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 2),
            "/body/DocFragment[1]/body/div[1]/span[1]/text()[1].2");
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 6),
            "/body/DocFragment[1]/body/div[1]/text()[1].1");
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 11), "/body/DocFragment[1]/body/text()[1].1");
}

TEST(KOReaderXPathResolver, ResumesParentTextAfterNestedElements) {
  const auto epub = epubWith("<html><body>One<div>Two<span>Three</span>Four</div>Five</body></html>");
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 12),
            "/body/DocFragment[1]/body/div[1]/text()[2].1");
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 16), "/body/DocFragment[1]/body/text()[2].1");
}

TEST(KOReaderXPathResolver, SkipsWhitespaceAnchorsWithoutRenumberingNodes) {
  const auto epub = epubWith("<html><body> \n<div> \t<span>Alpha</span> \n<em/>Bravo</div> \n</body></html>");
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 0),
            "/body/DocFragment[1]/body/div[1]/span[1]/text()[1].0");
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 9),
            "/body/DocFragment[1]/body/div[1]/text()[2].0");
  EXPECT_EQ(ChapterXPathResolver::findXPathForProgress(epub, 0, 1.0f), "/body/DocFragment[1]/body/div[1]/text()[2].5");
}

TEST(KOReaderXPathResolver, TrimsProgressEndpointAcrossStreamChunkSizes) {
  const auto epub = epubWith("<html><body><div>Alpha\xC3\xA9 \t\n</div> \n</body></html>");
  for (const size_t chunk : {1, 2, 7, 1024}) {
    SCOPED_TRACE(chunk);
    epub->streamChunkSize = chunk;
    EXPECT_EQ(ChapterXPathResolver::findXPathForProgress(epub, 0, 1.0f),
              "/body/DocFragment[1]/body/div[1]/text()[1].6");
  }
}

TEST(KOReaderXPathResolver, PreservesLongTextNodeAcrossChunkAndUtf8Boundaries) {
  const auto epub =
      epubWith("<html><body><div>" + std::string(1007, 'a') + "\xC3\xA9<span>X</span>Tail</div></body></html>");
  for (const size_t chunk : {1, 7, 1024}) {
    SCOPED_TRACE(chunk);
    epub->streamChunkSize = chunk;
    EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 1007),
              "/body/DocFragment[1]/body/div[1]/text()[1].1007");
    EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 1010),
              "/body/DocFragment[1]/body/div[1]/text()[2].1");
  }
}

TEST(KOReaderXPathResolver, WhitespaceOnlyChapterDoesNotInventAnchor) {
  const auto epub = epubWith("<html><body> \n<div> \t</div></body></html>");
  EXPECT_TRUE(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 0).empty());
  EXPECT_TRUE(ChapterXPathResolver::findXPathForProgress(epub, 0, 1.0f).empty());
  EXPECT_TRUE(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 0, 1).empty());
}

TEST(KOReaderXPathResolver, PreservesNonAsciiSpacesAsContent) {
  const auto epub = epubWith("<html><body><div>\xC2\xA0</div></body></html>");
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 0),
            "/body/DocFragment[1]/body/div[1]/text()[1].0");
  EXPECT_EQ(ChapterXPathResolver::findXPathForProgress(epub, 0, 1.0f), "/body/DocFragment[1]/body/div[1]/text()[1].1");
}

TEST(KOReaderXPathResolver, SplitFallbackSkipsWhitespaceOnlyMappedChildren) {
  const auto epub = epubWith("<html><body><section><div>Alpha \t</div><div> \n</div> </section></body></html>");
  for (const size_t chunk : {1, 7, 1024}) {
    SCOPED_TRACE(chunk);
    epub->streamChunkSize = chunk;
    EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 9, 2),
              "/body/DocFragment[1]/body/section[1]/div[1]/text()[1].4");
    EXPECT_EQ(ChapterXPathResolver::findXPathForProgress(epub, 0, 1.0f, 2),
              "/body/DocFragment[1]/body/section[1]/div[1]/text()[1].5");
  }
}

TEST(KOReaderXPathResolver, IgnoresNonVisibleTagsOutsideParagraphs) {
  const auto epub = epubWith("<html><body><div>One<STYLE>hidden</STYLE><rt>hidden</rt>Two</div></body></html>");
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 4),
            "/body/DocFragment[1]/body/div[1]/text()[2].1");
  EXPECT_EQ(ChapterXPathResolver::findXPathForProgress(epub, 0, 1.0f), "/body/DocFragment[1]/body/div[1]/text()[2].3");
}

TEST(KOReaderXPathResolver, WhitespaceTargetsAreIndependentOfStreamChunkSize) {
  const auto epub = epubWith("<html><body><div>  Alpha   </div><p>Bravo</p></body></html>");
  const auto internal = epubWith("<html><body><div>Alpha   Bravo</div></body></html>");
  for (const size_t chunk : {1, 2, 7, 1024}) {
    SCOPED_TRACE(chunk);
    epub->streamChunkSize = chunk;
    internal->streamChunkSize = chunk;
    EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 0),
              "/body/DocFragment[1]/body/div[1]/text()[1].1");
    EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 8),
              "/body/DocFragment[1]/body/p[1]/text()[1].0");
    EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(internal, 0, 6),
              "/body/DocFragment[1]/body/div[1]/text()[1].6");
    EXPECT_EQ(ChapterXPathResolver::findXPathForProgress(epub, 0, 0.5f), "/body/DocFragment[1]/body/p[1]/text()[1].0");
  }
}

TEST(KOReaderXPathResolver, PercentageOnlyPositionsDoNotRequireSourceLocators) {
  auto epub = epubWith(kNestedFixture);
  epub->sourceMapRequired = true;
  for (bool mapPresent : {false, true}) {
    epub->sourceMapPresent = mapPresent;
    const auto position =
        ProgressMapper::toCrossPoint(epub, {"", 0.5f}, 0, 10, PositionCoordinateSpace::SourceDocument);
    EXPECT_TRUE(position.valid);
    EXPECT_EQ(position.spineIndex, 0);
    EXPECT_GE(position.pageNumber, 4);
    EXPECT_LE(position.pageNumber, 5);
    // A real source locator still fails when its mapping is unavailable.
    const auto located = ProgressMapper::toCrossPoint(epub, {"/body/DocFragment[1]/body/p[1]", 0.5f}, 0, 10,
                                                      PositionCoordinateSpace::SourceDocument);
    EXPECT_FALSE(located.valid);
  }
}

// Beta.3 n° 21c (Matcha 7632743b/f131e6f9): the book's last page is sent as the book's end,
// also when the last chapter fits on one page; other one-page chapters keep their start.
CrossPointPosition exactTotal(const int spine, const int page, const int total) {
  CrossPointPosition position{spine, page, total};
  position.totalPagesExact = true;
  return position;
}

TEST(KOReaderBookEnd, LastPageOfTheBookIsSentAsItsEnd) {
  const std::string chapter = "<html><body><p>First paragraph.</p><p>Second paragraph.</p></body></html>";
  auto epub = std::make_shared<Epub>(std::vector<std::string>{chapter, chapter, chapter});

  const auto onePageEnd = ProgressMapper::toKOReader(epub, exactTotal(2, 0, 1));
  ASSERT_TRUE(onePageEnd.valid);
  EXPECT_FLOAT_EQ(onePageEnd.percentage, 1.0f);
  EXPECT_EQ(onePageEnd.xpath.rfind("/body/DocFragment[3]/", 0), 0u) << onePageEnd.xpath;
  EXPECT_EQ(onePageEnd.xpath, ChapterXPathResolver::findXPathForProgress(epub, 2, 1.0f));

  // The page-start anchors would point at the last page's top: the end wins.
  CrossPointPosition anchored = exactTotal(2, 3, 4);
  anchored.hasVisibleTextOffset = true;
  anchored.visibleTextOffset = 0;
  anchored.hasParagraphIndex = true;
  anchored.paragraphIndex = 1;
  const auto lastOfFour = ProgressMapper::toKOReader(epub, anchored);
  EXPECT_FLOAT_EQ(lastOfFour.percentage, 1.0f);
  EXPECT_EQ(lastOfFour.xpath, onePageEnd.xpath);

  // A one-page chapter before the end still goes out as its start.
  const auto middle = ProgressMapper::toKOReader(epub, exactTotal(1, 0, 1));
  EXPECT_NEAR(middle.percentage, 1.0f / 3.0f, 1e-4f);
  EXPECT_EQ(middle.xpath, ChapterXPathResolver::findXPathForProgress(epub, 1, 0.0f));
  // So does the last chapter's first page when it has more.
  EXPECT_LT(ProgressMapper::toKOReader(epub, exactTotal(2, 0, 4)).percentage, 1.0f);
}

// L1 FIN-1: while a long last chapter is still being laid out (or only a partial cache from an
// earlier session is loaded), the total is the pages built so far. Its last page is not the
// end of the book: no 100 %, and the page goes out as itself.
TEST(KOReaderBookEnd, AnEstimatedTotalNeverSendsTheEnd) {
  std::string chapter = "<html><body>";
  for (int i = 0; i < 80; ++i) chapter += "<p>A paragraph long enough to spread over many pages.</p>";
  chapter += "</body></html>";
  auto epub = std::make_shared<Epub>(std::vector<std::string>{chapter, chapter, chapter});

  for (const int total : {1, 4, 40}) {
    const CrossPointPosition built{2, total - 1, total};  // totalPagesExact stays false
    const auto mapped = ProgressMapper::toKOReader(epub, built);
    ASSERT_TRUE(mapped.valid) << total;
    EXPECT_LT(mapped.percentage, 1.0f) << total;
    EXPECT_NE(mapped.xpath, ChapterXPathResolver::findXPathForProgress(epub, 2, 1.0f)) << total;
    EXPECT_FLOAT_EQ(mapped.percentage, ProgressMapper::toKOReader(epub, exactTotal(2, total - 1, total + 1)).percentage)
        << "an estimate maps like the same page of a longer chapter (" << total << ")";
  }
}

// L2 RT-1: the end of the book comes back as the last page of the last chapter, not as its
// start nor past its end, also when that chapter has a single page.
TEST(KOReaderBookEnd, TheEndComesBackAsTheLastPage) {
  const std::string chapter = "<html><body><p>First paragraph.</p><p>Second paragraph.</p></body></html>";
  auto epub = std::make_shared<Epub>(std::vector<std::string>{chapter, chapter, chapter});

  for (const int total : {1, 2, 4, 40}) {
    const auto sent = ProgressMapper::toKOReader(epub, exactTotal(2, total - 1, total));
    ASSERT_FLOAT_EQ(sent.percentage, 1.0f) << total;
    for (const int current : {2, 0}) {
      const auto back = ProgressMapper::toCrossPoint(epub, sent, current, current == 2 ? total : 3);
      ASSERT_TRUE(back.valid) << total;
      EXPECT_EQ(back.spineIndex, 2) << total;
      if (current == 2) {
        EXPECT_EQ(back.pageNumber, total - 1) << total;
        EXPECT_EQ(back.totalPages, total) << total;
      } else {
        EXPECT_GE(back.pageNumber, 0) << total;
        EXPECT_LT(back.pageNumber, std::max(1, back.totalPages)) << total;
      }
    }
  }
}

// Beta.3 n° 34 (Matcha 3ef5a3db): items without text after the last chapter (an empty last
// chapter, a blank end page) are not pages of the book. The last page of the last chapter with
// text is the end, and a position on an empty item after it is the same end, not an error.
TEST(KOReaderBookEnd, EmptyItemsAfterTheLastChapterAreItsEnd) {
  const std::string chapter = "<html><body><p>First paragraph.</p><p>Second paragraph.</p></body></html>";
  const std::string empty = "<html><head><title>End</title></head><body><div></div></body></html>";
  auto epub = std::make_shared<Epub>(std::vector<std::string>{chapter, chapter, empty, empty});
  EXPECT_EQ(ProgressMapper::lastContentSpineIndex(epub), 1);
  const std::string end = ChapterXPathResolver::findXPathForProgress(epub, 1, 1.0f);
  ASSERT_FALSE(end.empty());

  const auto lastText = ProgressMapper::toKOReader(epub, exactTotal(1, 1, 2));
  EXPECT_TRUE(lastText.valid);
  EXPECT_FLOAT_EQ(lastText.percentage, 1.0f);
  EXPECT_EQ(lastText.xpath, end);
  for (const int spine : {2, 3}) {
    const auto onEmpty = ProgressMapper::toKOReader(epub, exactTotal(spine, 0, 1));
    EXPECT_TRUE(onEmpty.valid) << spine;
    EXPECT_FLOAT_EQ(onEmpty.percentage, 1.0f) << spine;
    EXPECT_EQ(onEmpty.xpath, end) << spine;
  }
  // Not before the last page, and not from an estimated total.
  EXPECT_LT(ProgressMapper::toKOReader(epub, exactTotal(1, 0, 2)).percentage, 1.0f);
  EXPECT_LT(ProgressMapper::toKOReader(epub, CrossPointPosition{1, 1, 2}).percentage, 1.0f);
  // The end comes back in the last chapter with text, on its last page.
  const auto back = ProgressMapper::toCrossPoint(epub, lastText, 1, 2);
  EXPECT_EQ(back.spineIndex, 1);
  EXPECT_EQ(back.pageNumber, 1);
}

// L2 IMG-1: a small last item that only shows an image (a final illustration, a back cover)
// is a page of the book: the end is that item, not the chapter before it.
TEST(KOReaderBookEnd, ALastItemWithOnlyAnImageIsAPage) {
  const std::string chapter = "<html><body><p>First paragraph.</p><p>Second paragraph.</p></body></html>";
  const std::string empty = "<html><body><div></div></body></html>";
  for (const std::string& picture :
       {std::string("<html><body><div><img src=\"back.jpg\" alt=\"\"/></div></body></html>"),
        std::string("<html xmlns:xlink=\"http://www.w3.org/1999/xlink\"><body><svg><image xlink:href=\"p.jpg\"/>"
                    "</svg></body></html>")}) {
    auto epub = std::make_shared<Epub>(std::vector<std::string>{chapter, chapter, picture, empty});
    EXPECT_EQ(ChapterXPathResolver::spineItemHasContent(epub, 2), std::optional<bool>(true));
    EXPECT_EQ(ChapterXPathResolver::spineItemHasContent(epub, 3), std::optional<bool>(false));
    EXPECT_EQ(ProgressMapper::lastContentSpineIndex(epub), 2);
    // The last page of the text is not the end yet.
    EXPECT_LT(ProgressMapper::toKOReader(epub, exactTotal(1, 1, 2)).percentage, 1.0f);
    // The picture's page is the end, and it can be sent although it has no text.
    for (const int spine : {2, 3}) {
      const auto end = ProgressMapper::toKOReader(epub, exactTotal(spine, 0, 1));
      EXPECT_TRUE(end.valid) << spine;
      EXPECT_FLOAT_EQ(end.percentage, 1.0f) << spine;
      EXPECT_EQ(end.xpath, "/body/DocFragment[3]/body") << spine;
    }
  }
}

// L1 ERR-34: an item that cannot be read is unknown, never empty. Unknown gives no end of the
// book at all, rather than an early one.
TEST(KOReaderBookEnd, AnUnreadableItemIsNeverTakenForEmpty) {
  const std::string chapter = "<html><body><p>First paragraph.</p><p>Second paragraph.</p></body></html>";
  const std::string empty = "<html><body><div></div></body></html>";
  auto epub = std::make_shared<Epub>(std::vector<std::string>{chapter, chapter, empty});
  EXPECT_EQ(ChapterXPathResolver::spineItemHasContent(epub, 1), std::optional<bool>(true));
  EXPECT_EQ(ChapterXPathResolver::spineItemHasContent(epub, 2), std::optional<bool>(false));
  epub->failRead = true;
  EXPECT_EQ(ChapterXPathResolver::spineItemHasContent(epub, 2), std::nullopt);
  EXPECT_EQ(ProgressMapper::lastContentSpineIndex(epub), -1);
  CrossPointPosition lastPage = exactTotal(1, 1, 2);
  EXPECT_FALSE(ProgressMapper::isBookEnd(lastPage, -1));
  lastPage.spineIndex = 2;
  lastPage.pageNumber = 0;
  lastPage.totalPages = 1;
  EXPECT_FALSE(ProgressMapper::isBookEnd(lastPage, -1));
  epub->failRead = false;
  EXPECT_EQ(ProgressMapper::lastContentSpineIndex(epub), 1);
}

// L1 SIZE-t: a last item over 4 KB is content without being parsed, even when it shows nothing
// (the size rule alone decides: an unparsed big item is never taken for empty).
TEST(KOReaderBookEnd, ABigLastItemIsNeverParsed) {
  const std::string chapter = "<html><body><p>First paragraph.</p><p>Second paragraph.</p></body></html>";
  std::string bigEmpty = "<html><body><div>";
  while (bigEmpty.size() < 6000) bigEmpty += "<!-- nothing to show on this page -->\n";
  bigEmpty += "</div></body></html>";
  auto epub = std::make_shared<Epub>(std::vector<std::string>{chapter, chapter, bigEmpty});
  EXPECT_EQ(ChapterXPathResolver::spineItemHasContent(epub, 2), std::optional<bool>(false));
  epub->failRead = true;  // proves no item is read
  EXPECT_EQ(ProgressMapper::lastContentSpineIndex(epub), 2);
  epub->failRead = false;
  EXPECT_LT(ProgressMapper::toKOReader(epub, exactTotal(1, 1, 2)).percentage, 1.0f);
}

TEST(KOReaderBookEnd, ABookEndingWithTextKeepsItsLastChapter) {
  const std::string chapter = "<html><body><p>First paragraph.</p><p>Second paragraph.</p></body></html>";
  auto epub = std::make_shared<Epub>(std::vector<std::string>{chapter, chapter, chapter});
  EXPECT_EQ(ProgressMapper::lastContentSpineIndex(epub), 2);
  EXPECT_LT(ProgressMapper::toKOReader(epub, exactTotal(1, 1, 2)).percentage, 1.0f);
  // A large last item is never parsed: it has text.
  std::string big = "<html><body>";
  while (big.size() < 6000) big += "<p>Some more text for a long last chapter.</p>";
  big += "</body></html>";
  EXPECT_EQ(ProgressMapper::lastContentSpineIndex(std::make_shared<Epub>(std::vector<std::string>{chapter, big})), 1);
}

// An HTML entity counts as the characters it stands for, with or without a DOCTYPE that declares
// it (Matcha 3a3078d): positions after it were one character late, or could not be resolved.
TEST(KOReaderXPathResolver, CountsHtmlEntitiesAsTheLayoutDoes) {
  const std::string body =
      "<html><head><title>x&nbsp;</title></head><body><p>A&nbsp;b &mdash; c&unknown;</p><p>&nbsp;</p>"
      "<p>Charlie &amp; delta</p></body></html>";
  for (const char* prolog :
       {"", "<!DOCTYPE html>", "<!doctype html>",
        "\xEF\xBB\xBF<?xml version=\"1.0\"?>\n<!-- a > b -->\n<!DOCTYPE html>\n",
        "<!DOCTYPE html PUBLIC \"-//W3C//DTD XHTML 1.1//EN\" \"http://www.w3.org/TR/xhtml11/DTD/xhtml11.dtd\">"}) {
    SCOPED_TRACE(prolog);
    const auto epub = epubWith(prolog + body);
    // A, the space, b, the dash with its spaces, c, the unknown name as written.
    EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 2),
              "/body/DocFragment[1]/body/p[1]/text()[1].2");
    EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 6),
              "/body/DocFragment[1]/body/p[1]/text()[1].6");
    EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, 25),
              "/body/DocFragment[1]/body/p[3]/text()[1].8");
    EXPECT_EQ(ChapterXPathResolver::findXPathForParagraph(epub, 0, 3), "/body/DocFragment[1]/body/p[3]");
    EXPECT_EQ(ChapterXPathResolver::findXPathForProgress(epub, 0, 1.0f), "/body/DocFragment[1]/body/p[3]/text()[1].15");
    EXPECT_EQ(ChapterXPathResolver::spineItemHasContent(epub, 0), std::optional<bool>(true));
  }
}

// The layout shows a bare '&' as written: positions after it are those of the same text in good XML,
// however the chapter is cut into chunks.
TEST(KOReaderXPathResolver, CountsABareAmpersandAsTheLayoutDoes) {
  const auto chapter = [](const std::string& amp) {
    return "<html><body><p>AT" + amp + "T " + amp + " R" + amp + "D</p><p>Bravo " + amp + "</p></body></html>";
  };
  const auto good = epubWith(chapter("&amp;"));
  const auto bare = epubWith(chapter("&"));
  for (const size_t chunk : {1, 7, 4096}) {
    bare->streamChunkSize = chunk;
    for (uint32_t offset = 0; offset < 16; ++offset) {
      SCOPED_TRACE(offset);
      const std::string expected = ChapterXPathResolver::findXPathForVisibleTextOffset(good, 0, offset);
      EXPECT_FALSE(expected.empty());
      EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(bare, 0, offset), expected);
    }
    EXPECT_EQ(ChapterXPathResolver::findXPathForParagraph(bare, 0, 2), "/body/DocFragment[1]/body/p[2]");
    EXPECT_EQ(ChapterXPathResolver::findXPathForProgress(bare, 0, 1.0f),
              ChapterXPathResolver::findXPathForProgress(good, 0, 1.0f));
  }
}

// A start that cannot be decided is parsed as it stands: no second DOCTYPE, no broken prolog.
TEST(KOReaderXPathResolver, LeavesAnUndecidablePrologAlone) {
  const std::string body = "<html><body><p>Alpha</p><p>Bravo</p></body></html>";
  const std::string anchor = "/body/DocFragment[1]/body/p[2]/text()[1].2";
  const auto split = epubWith("<?xml version='1.0'?><!DOCTYPE html>" + body);
  for (const size_t chunk : {1, 5, 24, 30}) {
    SCOPED_TRACE(chunk);
    split->streamChunkSize = chunk;
    EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(split, 0, 7), anchor);
  }
  const auto subset = epubWith("<!DOCTYPE html [<!ELEMENT br EMPTY>]>" + body);
  EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(subset, 0, 7), anchor);
}

// The reference is KOReader's own engine, not what OrbitInk reads back from itself.
TEST(KOReaderEngine, WritesAndReadsThePositionsOfCrengine) {
  for (const auto& chapter : CRENGINE_CHAPTERS) {
    SCOPED_TRACE(chapter.name);
    const auto epub = epubWith(std::string("<html>\n<head><title>t</title></head>\n") + chapter.body + "\n</html>");
    for (const size_t chunk : {1, 7, 1024}) {
      epub->streamChunkSize = chunk;
      for (const auto& position : chapter.positions) {
        EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, position.offset), position.xpath);
        const auto received = ProgressMapper::toCrossPoint(epub, {position.xpath, 0.5f}, 0, 10);
        EXPECT_TRUE(received.valid && received.hasVisibleTextOffset) << position.xpath;
        EXPECT_EQ(received.visibleTextOffset, position.offset) << position.xpath;
      }
    }
  }
}

// A place reached in BookOrbit's web reader opens on the same letter.
TEST(BookOrbitWebReader, OpensItsPlacesOnTheSameLetter) {
  for (const auto& web : BOOKORBIT_WEB_CHAPTERS) {
    SCOPED_TRACE(web.name);
    const auto chapter = std::find_if(CRENGINE_CHAPTERS.begin(), CRENGINE_CHAPTERS.end(),
                                      [&web](const auto& c) { return std::string_view(c.name) == web.name; });
    ASSERT_NE(chapter, CRENGINE_CHAPTERS.end());
    const auto epub = epubWith(std::string("<html>\n<head><title>t</title></head>\n") + chapter->body + "\n</html>");
    for (const auto& position : web.positions) {
      const auto received = ProgressMapper::toCrossPoint(epub, {position.xpath, 0.5f}, 0, 10);
      EXPECT_TRUE(received.valid && received.hasVisibleTextOffset) << position.xpath;
      EXPECT_EQ(received.visibleTextOffset, position.offset) << position.xpath;
    }
  }
}

// crengine cuts a text longer than 8192 characters after a space: it opens "m1550" at text()[2].0.
TEST(KOReaderEngine, CutsLongTextsAsCrengineDoes) {
  std::string text;
  for (int i = 0; i < 2500; ++i) text += (i ? " m" : "m") + std::to_string(i);
  const auto epub = epubWith("<html><body><p>" + text + "</p></body></html>");
  const struct {
    const char* word;
    const char* xpath;
  } cases[] = {{"m1549", "/body/DocFragment[1]/body/p[1]/text()[1].8184"},
               {"m1551", "/body/DocFragment[1]/body/p[1]/text()[2].6"},
               {"m2499", "/body/DocFragment[1]/body/p[1]/text()[2].5694"}};
  for (const auto& c : cases) {
    const auto offset = static_cast<uint32_t>(text.find(c.word));
    EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, offset), c.xpath);
    EXPECT_EQ(ProgressMapper::toCrossPoint(epub, {c.xpath, 0.5f}, 0, 10).visibleTextOffset, offset) << c.xpath;
  }
}

// Positions written by earlier versions: a number past the last text still opens its element.
TEST(KOReaderEngine, KeepsAnOldPositionInsideItsElement) {
  const auto epub = epubWith("<html><body><p>First</p><h2>\n <img/>\n <br/>3</h2><p>Last</p></body></html>");
  const auto old = ProgressMapper::toCrossPoint(epub, {"/body/DocFragment[1]/body/h2[1]/text()[3].0", 0.9f}, 0, 10);
  EXPECT_EQ(old.visibleTextOffset, 5u);
}

TEST(KOReaderEngine, ReadsAnOffsetJustPastTheText) {
  const auto epub = epubWith("<html><body><p>Alpha<b>x</b>tail</p><p>Next</p></body></html>");
  for (const auto& [xpath, offset] : {std::pair{"/body/DocFragment[1]/body/p[1]/text()[1].5", 5u},
                                      std::pair{"/body/DocFragment[1]/body/p[1]/text()[2].4", 10u}}) {
    EXPECT_EQ(ProgressMapper::toCrossPoint(epub, {xpath, 0.5f}, 0, 10).visibleTextOffset, offset) << xpath;
  }
}
