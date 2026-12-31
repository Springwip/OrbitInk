#pragma once

#include <array>
#include <string>
#include <vector>

#include "EpdFontFamily.h"
#include "HalDisplay.h"

class GfxRenderer {
 public:
  std::array<int, 4> insets{};
  int getScreenWidth() const { return 800; }
  int getScreenHeight() const { return 480; }
  int getLineHeight(int) const { return 20; }
  int getTextWidth(int, const char* text, EpdFontFamily::Style = EpdFontFamily::REGULAR) const {
    ++measures;
    return static_cast<int>(std::string(text).size()) * 8;
  }
  int getSpaceWidth(int, EpdFontFamily::Style = EpdFontFamily::REGULAR) const { return 8; }
  std::vector<std::string> wrappedText(int, const char* text, int, int maxLines, EpdFontFamily::Style) const {
    ++measures;
    if (maxLines <= 0 || text == nullptr || text[0] == '\0') return {};
    return {text};
  }
  void displayBuffer(const HalDisplay::RefreshMode mode = HalDisplay::FAST_REFRESH) const {
    frames += mode == HalDisplay::HALF_REFRESH ? 'H' : 'F';
  }
  void displayProgressFrame() const { frames += 'P'; }
  mutable std::string frames;  // one letter per refresh: Half, Fast or Progress
  mutable int measures = 0;    // texts measured, for the render lock it takes on the reader
  void fillRect(int, int, int, int, bool = true) const {}
  void drawLine(int, int, int, int) const { ++drawnLines; }
  void fillPolygon(const int*, const int*, int, bool) const { ++drawnTriangles; }
  int lineCount() const { return drawnLines; }
  int triangleCount() const { return drawnTriangles; }

 private:
  mutable int drawnLines = 0;
  mutable int drawnTriangles = 0;
};
