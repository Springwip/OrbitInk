#pragma once

#include <Icon.h>

#include <cstdint>
#include <string>
#include <vector>

#include "activities/Activity.h"
#include "components/themes/BaseTheme.h"
#include "util/ButtonNavigator.h"

// The book's detail (beta4.json `book-local`, "Fiche livre"): choosing a book in the Library,
// in an open series, in Home or in In progress shows it before reading. The header with Back
// and "More", the cover with the author, the title, the series link, where the book is, its
// progress and the primary action, then the synopsis (4 lines, "Read full synopsis" when it
// is cut), the book's own statistics and the next volume in a scroll flow that snaps to
// whole blocks. The full synopsis (`synopsis-full`) is a second mode of the same screen.
// Everything is read once in onEnter() (and again when the next volume is opened in place),
// so drawing reads no file but the cover thumbnails.
class BookSheetActivity final : public Activity {
 public:
  // Where the detail was opened from: its tab in the navigation bar. A book on the card has
  // its actions behind "More" (BookActionFlow, run by the screen that opened the detail).
  enum class Origin : uint8_t { Library, Home, Catalog };
  // MenuResult::action set when "More" asks the opening screen for the book's actions, and when a
  // BookOrbit book's detail asks the catalog to download it, then open it or not.
  static constexpr int kResultBookActions = 1;
  static constexpr int kResultDownloadRead = 2;
  static constexpr int kResultDownloadOnly = 3;

  // A book only on the BookOrbit server (beta4.json `book-remote`), as the catalog read it.
  struct RemoteBook {
    int64_t id = 0;
    std::string title;
    std::string author;
    std::string series;
    std::string seriesIndex;
    std::string summary;    // plain text (synopsis_text::plain)
    std::string coverPath;  // a BMP at the card's cover size, or empty
    float percent = -1.0f;  // this account's progress on the server, 0-100; -1 unknown
  };

  BookSheetActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string path,
                    Origin origin = Origin::Home)
      : Activity("BookSheet", renderer, mappedInput), path(std::move(path)), origin(origin) {}
  BookSheetActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, RemoteBook book);
  // The card's cover size, for a caller preparing a remote book's cover.
  static void coverSize(int& width, int& height);

  // True when the sheet can show this book; other formats open straight in the reader.
  static bool supports(const std::string& path);
  // A small cover thumbnail's path for `bookPath`, generated when the book is already
  // indexed (cheap) and left missing otherwise; shared with the Statistics screen.
  static std::string smallCover(const GfxRenderer& renderer, const std::string& bookPath, int width, int height);
  static bool drawCoverFile(const GfxRenderer& renderer, const std::string& thumb, int x, int y, int width, int height);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  uint32_t screenKey() const override { return screenKeyOf(page); }

 private:
  // The blocks of the scroll flow after the card, each kept whole on one page.
  enum class Block : uint8_t { Synopsis, SynopsisLink, Stats, Next, Count };
  // A physical-button stop: a control, or a page without one.
  enum class Stop : uint8_t { Primary, DownloadOnly, Series, FullSynopsis, NextDetail, NextRead, Page };

  void load();
  void measureSummary();
  int cardBottom() const;
  Rect backRect() const;
  Rect seriesRect() const;
  Rect primaryRect() const;
  Rect downloadOnlyRect() const;
  const char* primaryLabel() const;
  void formatState(char* out, size_t size) const;
  void loadSyncLine();
  void layout();
  void finishWith(int action);
  void openReader();
  void openNext();
  void openFullSynopsis();
  void closeFullSynopsis();
  void act(Stop stop);
  bool handleNavTap(int x, int y);
  void turnPage(int delta);
  void drawCard() const;
  int titleFont() const;
  // The A4's card: the text column beside the cover.
  int cardRise() const;
  int columnHeight() const;
  int columnTop() const;
  // The Metalio's cover, and a centred link.
  void drawJacket() const;
  void drawCentredLink(const Rect& box, const char* label, const freeink::Icon* icon, bool selected) const;
  void drawSynopsis(int top) const;
  Rect synopsisLinkRect() const;
  void drawSynopsisLink() const;
  int drawStats(int top) const;
  void drawNext(int top) const;
  void renderFullSynopsis();
  int viewBottom() const;
  bool hasPercent() const;
  bool focused(Stop stop) const;

  std::string path;
  Origin origin = Origin::Home;
  bool remote = false;  // a BookOrbit book not on the card
  std::string title;
  std::string author;
  std::string summary;  // paragraphs separated by '\n'
  std::string cachePath;
  std::string thumbPath;
  std::string seriesName;
  std::string seriesLine;  // "Dune · Volume 1", the series alone, or empty
  int16_t titleDrop = 0;   // what a second title line adds above the author
  int16_t flowDrop = 0;    // what the rest of the card and the flow come down
  std::string syncLine;    // "Synced · 14:28" from the book's last settled BookOrbit sync, or empty
  std::string nextPath;
  std::string nextTitle;
  std::string nextVolume;  // "Volume 2 · Author"
  std::string nextPercent;
  std::string nextThumb;
  float percent = -1.0f;
  bool statsShown = false;
  bool completed = false;
  bool abandoned = false;  // BookOrbit's abandoned mark, for a book not finished
  int readNumber = 1;      // 2 and more after "Read again" (shown beside where the book is)
  bool summaryCut = false;
  int summaryLines = 0;
  uint32_t readingSeconds = 0;
  uint32_t timeLeftSeconds = 0;
  bool timeLeftKnown = false;
  uint8_t startDay = 0;
  uint8_t startMonth = 0;

  // The flow laid out by layout(): each block's page (-1 when absent) and top.
  int8_t blockPage[static_cast<int>(Block::Count)]{};
  int16_t blockTop[static_cast<int>(Block::Count)]{};
  int pages = 1;
  int page = 0;
  static constexpr int kStopsMax = 12;
  Stop stops[kStopsMax]{};
  int8_t stopPage[kStopsMax]{};
  int stopCount = 0;
  int focus = -1;  // index in stops; -1 until a physical button moves it

  // The full synopsis: its wrapped lines, kept only while it is open.
  bool fullSynopsis = false;
  std::vector<std::string> synopsisLines;
  int synopsisPage = 0;

  ButtonNavigator buttonNavigator;
};
