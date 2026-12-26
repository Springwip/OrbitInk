#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "BookOrbitHomeStore.h"
#include "activities/Activity.h"
#include "activities/home/BookActionFlow.h"
#include "util/ButtonNavigator.h"

// In progress (beta4.json `in-progress`, RFC-0001 "In progress"): every book being read, the
// card's in recent reading order then the books the last BookOrbit sync listed as being read
// elsewhere, under All / On this reader. A book on the card resumes from its play button;
// one only on the server opens its catalog page to download it. A row opens the book's
// detail. Everything is read once in onEnter(): no network, so another local book is always
// one tap away. Finished books are left out; an unknown state is kept.
class InProgressActivity final : public Activity, private BookActionFlow::Host {
 public:
  InProgressActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("InProgress", renderer, mappedInput) {}
  // "Switch book" from the reading menu: the open book is left out, and Back returns to it
  // (RFC-0001: Cancel returns to the page).
  InProgressActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string openBook)
      : Activity("InProgress", renderer, mappedInput), openBook(std::move(openBook)), fromReader(true) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  uint32_t screenKey() const override { return screenKeyOf(page); }

 private:
  struct Entry {
    std::string path;  // on the card; empty for a book only on the server
    std::string title;
    std::string author;
    std::string thumb;  // the row's cover file, empty when none
    float progress = -1.0f;
    int32_t remoteId = 0;
  };
  enum class Part : uint8_t { Action, Detail };

  void load();
  // The entries the current filter shows, in order.
  int shownCount() const;
  const Entry& shown(int index) const;
  int rowsPerPage() const;
  int listTop() const;
  int rowTop(int row) const;
  void activate(int index, Part part);
  void setFilter(bool local);
  // BookActionFlow::Host: "More" on a book's detail.
  void openBookDialog(std::unique_ptr<Activity>&& child, ActivityResultHandler handler) override;
  void onBookActionDone(const std::string& path, BookActionFlow::Outcome outcome) override;

  std::vector<Entry> entries;
  int localCount = 0;  // the card's books come first in `entries`
  bool localOnly = false;
  int page = 0;
  int focus = -1;  // physical buttons: 2 * row + part, -1 for none
  uint32_t cacheTime = 0;
  bool hasAccount = false;
  ButtonNavigator buttonNavigator;
  std::string openBook;  // the reader's book, left out of the list
  bool fromReader = false;
};
