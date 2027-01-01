// The text of HTML dictionary definitions, line by line, against a browser (see make_dictionary_cases.cjs).
#include <DictHtmlRenderer.h>
#include <HalStorage.h>
#include <gtest/gtest.h>

#include <fstream>
#include <sstream>
#include <string>

namespace {
// As DictionaryDefinitionActivity does: the formatted reading, then plain text when the HTML is not well formed.
std::string shownLines(const std::string& html) {
  Storage.files["dict"] = std::make_shared<std::string>("before" + html + "after");
  std::string raw;
  const DictHtmlRenderer::SpanSink sink{&raw, [](void* context, const StyledSpan& span) {
                                          auto& out = *static_cast<std::string*>(context);
                                          if (span.newlineBefore) out += '\n';
                                          out += span.text;
                                        }};
  DictHtmlRenderer renderer;
  if (!renderer.renderFromFileStreaming("dict", 6, html.size(), sink)) {
    raw.clear();
    EXPECT_TRUE(renderer.renderPlainTextFromFileStreaming("dict", 6, html.size(), sink));
  }
  // Only the words of each line count, as in the expected text.
  for (size_t at; (at = raw.find("\xC2\xA0")) != std::string::npos;) raw.replace(at, 2, " ");
  std::string out;
  std::istringstream lines(raw);
  for (std::string line; std::getline(lines, line);) {
    std::istringstream words(line);
    std::string joined;
    for (std::string word; words >> word;) joined += (joined.empty() ? "" : " ") + word;
    if (!joined.empty()) out += (out.empty() ? "" : " | ") + joined;
  }
  return out;
}
}  // namespace

TEST(DictionaryConformance, DefinitionsReadAsInABrowser) {
  std::ifstream file(CONFORMANCE_CASES_DIR "/dictionary.txt");
  ASSERT_TRUE(file);
  int count = 0;
  for (std::string row; std::getline(file, row); ++count) {
    const size_t tab = row.find('\t');
    ASSERT_NE(tab, std::string::npos);
    const std::string html = row.substr(0, tab);
    EXPECT_EQ(shownLines(html), row.substr(tab + 1)) << html;
  }
  EXPECT_EQ(count, 300);
}
