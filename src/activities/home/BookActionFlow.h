#pragma once

#include <memory>
#include <string>

#include "PendingOverlayResume.h"
#include "RecentBooksStore.h"
#include "activities/ActivityResult.h"

class Activity;
class GfxRenderer;
class MappedInputManager;

// The book's actions ("More" on its detail, a long press on a Library row), shared by every
// screen that shows a book on the card. The screen hosts the menu and its confirmations as
// its own child dialogs and is told when the book changed, so it can reload what it shows.
namespace BookActionFlow {

enum class Outcome : uint8_t {
  Changed,       // a setting, a status or the stats changed: reload the rows
  CacheDeleted,  // the reading cache was cleared
  Deleted,       // the file is gone from the card
};

class Host {
 public:
  virtual ~Host() = default;
  // Opens `child` as a dialog of the hosting screen; `handler` runs on that screen.
  virtual void openBookDialog(std::unique_ptr<Activity>&& child, ActivityResultHandler handler) = 0;
  virtual void onBookActionDone(const std::string& path, Outcome outcome) = 0;
  // Where "Sync progress" returns after the reboot into the sync.
  virtual PendingOverlayResume bookSyncReturn() = 0;
};

// The book at `path` as the actions need it: its Recents entry, else its file name as title.
RecentBook bookForPath(const std::string& path);

void show(Host& host, GfxRenderer& renderer, MappedInputManager& mappedInput, const RecentBook& book,
          bool ignoreInitialConfirmRelease = false);

// Asks, then deletes the book's file and everything kept for it (a swipe on a Library row).
void confirmDelete(Host& host, GfxRenderer& renderer, MappedInputManager& mappedInput, const RecentBook& book);

}  // namespace BookActionFlow
