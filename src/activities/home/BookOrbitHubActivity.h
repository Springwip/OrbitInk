#pragma once

#include <cstdint>
#include <string>

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "components/themes/BaseTheme.h"
#include "util/ButtonNavigator.h"

// The BookOrbit tab (beta.4 "Suivre & personnaliser" board): the account and its last sync
// with "Sync", the current book's progress, the newest server books not on the card
// ("Recently added", from the catalog's cached listing, which each sync refreshes, or a note
// saying why there are none), then "Sync history" and "Catalog". Everything is read from the card in onEnter(): opening
// it never touches the network; "Sync", a book to download and the catalog start their own network boot.
class BookOrbitHubActivity final : public Activity {
 public:
  BookOrbitHubActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("BookOrbitHub", renderer, mappedInput) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  uint32_t screenKey() const override { return screenKeyOf(menu.isActive()); }

  static constexpr int MAX_DOWNLOADS = ORBITINK_UI_DENSITY_HIGH ? 3 : 5;

 private:
  enum class Target : uint8_t { Sync, Download, Progress, Positions, Catalog, Menu };
  uint32_t downloadsSavedAt = 0;  // when the cached listing was written (0: unknown)
  struct Download {
    int64_t id = 0;
    std::string title;
    std::string author;
    std::string cover;  // the cover BMP on the card, or empty
  };
  struct Hit {
    Rect rect;
    Target target = Target::Sync;
    uint8_t arg = 0;
  };

  void load();
  void activate(Target target, int arg);
  void openMenu();
  int linksTop() const;
  int recentTop() const;
  int downloadRowsThatFit() const;
  Rect readingCover(int top) const;  // the cover of the book being read, in its row
#if ORBITINK_UI_DENSITY_HIGH
  // The account's band: its state and last sync, on the lines they need, beside its button.
  struct AccountText {
    const freeink::Icon* icon = nullptr;
    const char* state = "";
    char detail[80] = "";
    const char* label = "";
    const freeink::Icon* labelIcon = nullptr;
    int buttonWidth = 0;
    int textWidth = 0;
    int stateLines = 1;
    int detailLines = 1;
  };
  AccountText accountText() const;
  Rect accountBand() const;
  void drawAccount(bool isFocused) const;
  void drawReading(int top) const;
  int rowHeight(int index) const;
#endif

  // Why "Recently added" lists no book: no account, no cached listing yet (no sync since
  // the update, or offline), or every listed book already on the card.
  enum class RecentState : uint8_t { NoAccount, NoListing, AllOnCard, Listed };
  RecentState recentState = RecentState::NoAccount;
  bool hasAccount = false;
  uint32_t syncedAt = 0;  // Unix seconds of the last Home sync, 0 when never
  Download downloads[MAX_DOWNLOADS];
  int downloadCount = 0;
  std::string currentPath;
  std::string currentTitle;
  std::string currentCover;  // its small cover thumbnail
  float currentPercent = -1.0f;

  OptionPopup menu;  // "Account and sync", from the header
  ButtonNavigator buttonNavigator;
  // The rows the last render laid out, top to bottom; the focus walks them with the buttons.
  static constexpr int MAX_HITS = 1 + 2 + MAX_DOWNLOADS + 2;
  Hit hits[MAX_HITS];
  int hitCount = 0;
  int focus = -1;  // index into hits, -1 when nothing is selected (touch use)
};
