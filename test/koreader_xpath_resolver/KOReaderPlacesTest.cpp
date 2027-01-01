// The other half of ChapterHtmlSlimParserTest's PagesStartWhereKOReaderPutsTheirFirstWord: from the start of a page
// to the position KOReader's engine writes for the same word.
#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

#include "../chapter_html_slim_parser/KOReaderPlaces.h"
#include "ChapterXPathResolver.h"

TEST(KOReaderPlaces, APageStartIsSentAsKOReaderWritesIt) {
  for (const auto& chapter : KOREADER_PLACES) {
    SCOPED_TRACE(chapter.name);
    const auto epub = std::make_shared<Epub>(std::vector<std::string>{chapter.xhtml});
    for (const auto& place : chapter.places) {
      EXPECT_EQ(ChapterXPathResolver::findXPathForVisibleTextOffset(epub, 0, place.offset), place.xpath) << place.word;
    }
  }
}
