#pragma once

#include <cstdint>
#include <string>

#include "activities/Activity.h"
#include "util/ButtonNavigator.h"

// The book sheet (beta.4 "Fiche livre"): choosing a book in the Library, in an open series
// or in Home's other books shows it before reading. Cover, title, author, volume and series,
// progress with "Resume", the EPUB's summary, the book's own statistics and the next volume
// on the card. Everything is read once in onEnter() (and again when the next volume is
// opened in place), so drawing reads no file but the cover thumbnail.
class BookSheetActivity final : public Activity {
 public:
  BookSheetActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string path)
      : Activity("BookSheet", renderer, mappedInput), path(std::move(path)) {}

  // True when the sheet can show this book; other formats open straight in the reader.
  static bool supports(const std::string& path);
  // A small cover thumbnail's path for `bookPath`, generated when the book is already
  // indexed (cheap) and left missing otherwise; shared with the Statistics screen.
  static std::string smallCover(const GfxRenderer& renderer, const std::string& bookPath, int width, int height);
  static bool drawCoverFile(const GfxRenderer& renderer, const std::string& thumb, int x, int y, int width, int height);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class Focus : uint8_t { Resume, Next };

  void load();
  void openReader();
  void openNext();
  bool drawCover(const std::string& thumb, int x, int y, int width, int height) const;
  int drawStats(int top) const;
  void drawNext(int top) const;
  int coverWidth() const;
  int coverHeight() const;

  std::string path;
  std::string title;
  std::string author;
  std::string summary;
  std::string cachePath;
  std::string thumbPath;
  std::string volumeLine;  // "Volume 1 · Dune", the series alone, or empty
  std::string nextPath;
  std::string nextTitle;
  std::string nextVolume;  // "Volume 2"
  std::string nextThumb;
  float percent = -1.0f;
  bool statsShown = false;
  bool completed = false;
  uint32_t readingSeconds = 0;
  uint32_t timeLeftSeconds = 0;
  bool timeLeftKnown = false;
  uint8_t startDay = 0;
  uint8_t startMonth = 0;
  Focus focus = Focus::Resume;
  ButtonNavigator buttonNavigator;
  // Tap targets laid out by the last render.
  int resumeTop = 0;
  int resumeBottom = 0;
  int nextTop = -1;
  int nextBottom = -1;
};
