#include <AmpersandGuard.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "../../lib/Epub/Epub/htmlEntities.h"
#include "ContentOpfParser.h"
#include "Epub/BookMetadataCache.h"
#include "TocNavParser.h"
#include "TocNcxParser.h"

namespace {

// What expat reports: the text and the attribute values, or "error".
std::string parsed(const std::string& xml, const size_t chunk, const AmpersandGuard::EntityLookup lookup = nullptr) {
  std::string out;
  XML_Parser parser = XML_ParserCreate(nullptr);
  XML_SetUserData(parser, &out);
  XML_SetElementHandler(
      parser,
      [](void* data, const XML_Char*, const XML_Char** atts) {
        for (; *atts; atts += 2) *static_cast<std::string*>(data) += std::string("[") + atts[1] + "]";
      },
      [](void*, const XML_Char*) {});
  XML_SetCharacterDataHandler(parser, [](void* data, const XML_Char* text, const int len) {
    static_cast<std::string*>(data)->append(text, len);
  });
  AmpersandGuard guard(lookup);
  bool ok = true;
  for (size_t at = 0; ok && at < xml.size(); at += chunk) {
    ok = guard.parse(parser, std::string_view(xml).substr(at, chunk), at + chunk >= xml.size()) == XML_STATUS_OK;
  }
  XML_ParserFree(parser);
  return ok ? out : "error";
}

void expectAtEverySplit(const std::string& xml, const std::string& expected,
                        const AmpersandGuard::EntityLookup lookup = nullptr) {
  for (size_t chunk = 1; chunk <= xml.size(); ++chunk) {
    ASSERT_EQ(parsed(xml, chunk, lookup), expected) << xml << "\nchunk " << chunk;
  }
}

template <typename Parser>
std::vector<std::string> contents(const std::string& xml) {
  const std::string base;
  BookMetadataCache cache;
  Parser parser(base, xml.size(), &cache);
  EXPECT_TRUE(parser.setup());
  EXPECT_EQ(parser.write(reinterpret_cast<const uint8_t*>(xml.data()), xml.size()), xml.size());
  return cache.toc;
}

}  // namespace

TEST(AmpersandGuard, ShowsABareAmpersandAsWritten) {
  expectAtEverySplit("<p>AT&T, Tom & Jerry, a && b, &; &#; &#x; &#12a; &1; end&</p>",
                     "AT&T, Tom & Jerry, a && b, &; &#; &#x; &#12a; &1; end&");
  expectAtEverySplit("<a href=\"x?a=1&b=2&c\">t</a>", "[x?a=1&b=2&c]t");
  const std::string longName(100, 'n');
  expectAtEverySplit("<p>&" + longName + ";</p>", "&" + longName + ";");
}

TEST(AmpersandGuard, KeepsWellFormedReferences) {
  expectAtEverySplit("<p a=\"&quot;&#233;\">&amp;&lt;&gt;&apos;&#x41;&#66;&amp;amp;</p>", "[\"\xC3\xA9]&<>'AB&amp;");
}

TEST(AmpersandGuard, LeavesCdataAlone) {
  expectAtEverySplit("<p><![CDATA[a & b &amp; ]] ]>]]>c & d</p>", "a & b &amp; ]] ]>c & d");
}

TEST(AmpersandGuard, LeavesOtherMarkupErrorsToExpat) {
  expectAtEverySplit("<p>a & b</q>", "error");
  expectAtEverySplit("<p>a & b", "error");
  expectAtEverySplit("<p>&nbsp;</p>", "error");  // without a lookup nor a DOCTYPE
}

TEST(AmpersandGuard, LeavesUtf16Alone) {
  // U+2600 and U+0126 hold an '&' byte in one order or the other.
  for (const bool big : {false, true}) {
    std::string xml = big ? "\xFE\xFF" : "\xFF\xFE";
    for (const char16_t c : std::u16string(u"<p>\u2600 \u0126 \u2626 &amp;</p>")) {
      const char high = static_cast<char>(c >> 8);
      const char low = static_cast<char>(c & 0xFF);
      xml += big ? high : low;
      xml += big ? low : high;
    }
    expectAtEverySplit(xml, "\xE2\x98\x80 \xC4\xA6 \xE2\x98\xA6 &");
  }
}

TEST(AmpersandGuard, NamesOfTheLookupBecomeTextAndOthersStayAsWritten) {
  expectAtEverySplit("<p a=\"&eacute;\">Mis&eacute;rables&nbsp;&amp; &lt;&unknown; R&D; x</p>",
                     "[\xC3\xA9]Mis\xC3\xA9rables\xC2\xA0& <&unknown; R&D; x", lookupHtmlEntity);
}

TEST(AmpersandGuard, EntitiesDeclaredByTheFileAreItsOwn) {
  const std::string declared = "<!DOCTYPE p [<!ENTITY pub \"House\">]><p>&pub; & co</p>";
  if (parsed("<!DOCTYPE p [<!ENTITY pub \"House\">]><p>&pub;</p>", 4096) == "error") GTEST_SKIP();
  expectAtEverySplit(declared, "House & co", lookupHtmlEntity);
}

TEST(AmpersandInThePackage, KeepsTheBookOpenable) {
  const std::string empty;
  const std::string xml =
      "<package xmlns:dc=\"http://purl.org/dc/elements/1.1/\"><metadata><dc:title>Tom & Jerry</dc:title>"
      "<dc:creator>&Eacute;mile R&D</dc:creator></metadata></package>";
  ContentOpfParser parser(empty, empty, xml.size(), nullptr);
  ASSERT_TRUE(parser.setup());
  EXPECT_EQ(parser.write(reinterpret_cast<const uint8_t*>(xml.data()), xml.size()), xml.size());
  EXPECT_EQ(parser.title, "Tom & Jerry");
  EXPECT_EQ(parser.author, "\xC3\x89mile R&D");
}

TEST(AmpersandInTheContents, KeepsEveryEntry) {
  // Long enough for the parsers to take the file in several steps.
  std::string ncx = "<ncx><navMap>";
  std::string nav = "<html xmlns:epub=\"e\"><body><nav epub:type=\"toc\"><ol>";
  std::vector<std::string> expected;
  for (int i = 0; i < 60; ++i) {
    const std::string n = std::to_string(i);
    const std::string label = "Caf&eacute; & R&D " + n;
    ncx += "<navPoint><navLabel><text>" + label + "</text></navLabel><content src=\"" + n + ".html#a\"/></navPoint>";
    nav += "<li><a href=\"" + n + ".html#a\">" + label + "</a></li>";
    expected.push_back("Caf\xC3\xA9 & R&D " + n + "|" + n + ".html#a");
  }
  EXPECT_EQ(contents<TocNcxParser>(ncx + "</navMap></ncx>"), expected);
  EXPECT_EQ(contents<TocNavParser>(nav + "</ol></nav></body></html>"), expected);
}

// epub:type is a list of words, and a word that only starts like "toc" is not one of them.
TEST(TocNavParserTest, FindsTheContentsAmongSeveralTypes) {
  const auto book = [](const std::string& types) {
    return "<html><body><nav epub:type=\"" + types +
           "\"><ol><li><a href=\"a.html\">One</a></li></ol></nav></body></html>";
  };
  for (const char* types : {"toc", "toc landmarks", "doc-toc  toc", " toc "}) {
    EXPECT_EQ(contents<TocNavParser>(book(types)).size(), 1U) << types;
  }
  for (const char* types : {"", "landmarks", "toc-brief", "xtoc"}) {
    EXPECT_TRUE(contents<TocNavParser>(book(types)).empty()) << types;
  }
}
