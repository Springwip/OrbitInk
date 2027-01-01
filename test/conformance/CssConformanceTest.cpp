// Style resolution, compared with the cascade cssselect2 and tinycss2 compute
// (make_css_cases.py). Each sheet is checked as parsed, then again through the card cache.
#include <gtest/gtest.h>

#include <cmath>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>

#include "CssParser.h"

namespace {

std::vector<std::string> split(const std::string& text, const std::string& separator) {
  std::vector<std::string> parts;
  size_t start = 0;
  for (size_t at; (at = text.find(separator, start)) != std::string::npos; start = at + separator.size()) {
    parts.push_back(text.substr(start, at - start));
  }
  parts.push_back(text.substr(start));
  return parts;
}

using Values = std::map<std::string, std::string>;

Values resolve(const CssParser& css, const std::string& where) {
  std::vector<CssAncestorEntry> ancestors;
  for (const auto& step : split(where, ";")) {
    const auto parts = split(step, ",");
    CssAncestorEntry entry;
    entry.tag = parts[0];
    entry.classAttr = parts[1];
    entry.idAttr = parts[2];
    ancestors.push_back(entry);
  }
  const CssAncestorEntry self = ancestors.back();
  ancestors.pop_back();
  const CssStyle style = css.resolveStyle(self.tag, self.classAttr, ancestors, self.idAttr);

  Values values;
  const auto length = [&values](const char* name, const bool defined, const CssLength& value) {
    static constexpr const char* UNITS[] = {"px", "em", "rem", "pt", "%"};
    if (!defined) return;
    std::ostringstream text;
    text << std::round(value.value() * 1000) / 1000 << UNITS[static_cast<int>(value.unit)];
    values[name] = text.str();
  };
  const auto word = [&values](const char* name, const bool defined, const char* value) {
    if (defined) values[name] = value;
  };
  word("text-align", style.hasTextAlign(),
       style.textAlign == CssTextAlign::Center    ? "center"
       : style.textAlign == CssTextAlign::Right   ? "right"
       : style.textAlign == CssTextAlign::Justify ? "justify"
                                                  : "left");
  word("font-style", style.hasFontStyle(), style.fontStyle == CssFontStyle::Italic ? "italic" : "normal");
  word("font-weight", style.hasFontWeight(), style.fontWeight == CssFontWeight::Bold ? "bold" : "normal");
  word("display", style.hasDisplay(),
       style.display == CssDisplay::None     ? "none"
       : style.display == CssDisplay::Inline ? "inline"
       : style.display == CssDisplay::Block  ? "block"
                                             : "other");
  length("font-size", style.hasFontSize(), style.fontSize);
  length("text-indent", style.hasTextIndent(), style.textIndent);
  length("margin-top", style.hasMarginTop(), style.marginTop);
  length("margin-right", style.hasMarginRight(), style.marginRight);
  length("margin-bottom", style.hasMarginBottom(), style.marginBottom);
  length("margin-left", style.hasMarginLeft(), style.marginLeft);
  length("width", style.hasImageWidth(), style.imageWidth);
  length("height", style.hasImageHeight(), style.imageHeight);
  return values;
}

// A zero length is the same in every unit.
std::string withoutZeroUnit(const std::string& value) {
  return value.rfind("0", 0) == 0 && value.find_first_of("123456789") == std::string::npos ? "0" : value;
}

void check(const CssParser& css, const std::string& line, int& compared) {
  const auto parts = split(line, " | ");
  ASSERT_EQ(parts.size(), 3u) << line;
  Values expected;
  for (const auto& pair : split(parts[1], " ")) {
    if (const size_t equal = pair.find('='); equal != std::string::npos) {
      expected[pair.substr(0, equal)] = withoutZeroUnit(pair.substr(equal + 1));
    }
  }
  Values actual = resolve(css, parts[0]);
  for (auto& [name, value] : actual) value = withoutZeroUnit(value);
  for (const auto& skipped : split(parts[2], " ")) actual.erase(skipped);
  compared += static_cast<int>(expected.size());
  EXPECT_EQ(actual, expected) << "element: " << parts[0];
}

TEST(CssConformance, EveryElementMatchesTheReferenceCascade) {
  std::ifstream in(std::string(CONFORMANCE_CASES_DIR) + "/css.txt");
  std::string line, name;
  std::unique_ptr<CssParser> parsed, cached;
  int compared = 0;
  while (std::getline(in, line)) {
    if (line.rfind("=== ", 0) == 0) {
      name = line.substr(4);
      continue;
    }
    SCOPED_TRACE(name);
    if (line.rfind("sheet ", 0) == 0) {
      SCOPED_TRACE(line);
      HalFile file;
      file.attach(std::make_shared<std::string>(line.substr(6)));
      parsed = std::make_unique<CssParser>("/book");
      ASSERT_TRUE(parsed->loadFromStream(file));
      ASSERT_TRUE(parsed->saveToCache());
      cached = std::make_unique<CssParser>("/book");
      ASSERT_TRUE(cached->loadFromCache());
      continue;
    }
    check(*parsed, line, compared);
    check(*cached, line, compared);
  }
  EXPECT_GT(compared, 2000);
}

}  // namespace
