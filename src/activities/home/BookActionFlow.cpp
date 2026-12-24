#include "BookActionFlow.h"

#include <Arduino.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <I18n.h>
#include <LibraryBuilder.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>
#include <vector>

#include "BookActions.h"
#include "BookOrbitBookStates.h"
#include "FileBrowserActionActivity.h"
#include "RecentBooksStore.h"
#include "activities/ActivityManager.h"
#include "activities/reader/EpubReaderActivity.h"
#include "activities/util/ConfirmationActivity.h"
#include "activities/util/OptionSelectionActivity.h"
#include "sync/BookSyncFile.h"
#include "sync/SyncPending.h"

namespace BookActionFlow {
namespace {

void toastAndWait(const GfxRenderer& renderer, const char* message, const char* detail = nullptr) {
  BookActions::drawToast(renderer, message, detail);
  delay(1000);
}

// Asks before an action that cannot be undone, then runs it and reports the outcome.
template <typename Run>
void confirmThen(Host& host, GfxRenderer& renderer, MappedInputManager& mappedInput, const std::string& heading,
                 const RecentBook& book, Run run) {
  host.openBookDialog(makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, heading, book.title),
                      [&host, path = book.path, run](const ActivityResult& confirmation) {
                        if (confirmation.isCancelled) {
                          host.onBookActionDone(path, Outcome::Changed);
                          return;
                        }
                        host.onBookActionDone(path, run(path));
                      });
}

void promptRemoveFromRecents(Host& host, GfxRenderer& renderer, MappedInputManager& mappedInput,
                             const RecentBook& book) {
  host.openBookDialog(makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput,
                                                              std::string(tr(STR_REMOVE_FROM_RECENTS_ACTION)) + "?",
                                                              book.title, /*ignoreInitialConfirmRelease=*/false),
                      [&host, path = book.path](const ActivityResult& res) {
                        if (res.isCancelled) return;
                        if (RECENT_BOOKS.removeByPath(path)) host.onBookActionDone(path, Outcome::Changed);
                      });
}

void run(Host& host, GfxRenderer& renderer, MappedInputManager& mappedInput, const RecentBook& book,
         const FileBrowserAction action) {
  switch (action) {
    case FileBrowserAction::ToggleBookStatsTracking: {
      bool enabled = false;
      if (!BookActions::toggleBookStatsTracking(book.path, enabled)) {
        const std::string error = std::string(tr(STR_TRACK_READING_STATS)) + " " + tr(STR_FAILED_LOWER);
        toastAndWait(renderer, error.c_str());
      } else {
        toastAndWait(renderer, tr(STR_TRACK_READING_STATS), enabled ? tr(STR_ENABLED) : tr(STR_DISABLED));
      }
      host.onBookActionDone(book.path, Outcome::Changed);
      return;
    }
    case FileBrowserAction::SyncProgress:
      BookActions::syncProgress(renderer, mappedInput, book.path, host.bookSyncReturn());
      return;
    case FileBrowserAction::ReadingStats:
      host.openBookDialog(BookActions::createReadingStatsActivity(renderer, mappedInput, book.path, book.title),
                          [](const ActivityResult&) {});
      return;
    case FileBrowserAction::Delete:
      confirmDelete(host, renderer, mappedInput, book);
      return;
    case FileBrowserAction::DeleteCache:
      confirmThen(host, renderer, mappedInput, BookActions::confirmationHeading(StrId::STR_DELETE_CACHE), book,
                  [](const std::string& path) {
                    if (BookActions::clearBookCache(path)) return Outcome::CacheDeleted;
                    LOG_ERR("BKACT", "Failed to clear book cache for: %s", path.c_str());
                    return Outcome::Changed;
                  });
      return;
    case FileBrowserAction::DeleteStats:
      confirmThen(host, renderer, mappedInput, BookActions::confirmationHeading(StrId::STR_DELETE_BOOK_STATS), book,
                  [&renderer](const std::string& path) {
                    if (!BookActions::deleteBookStats(path))
                      LOG_ERR("BKACT", "Failed to delete book stats for: %s", path.c_str());
                    else
                      toastAndWait(renderer, tr(STR_BOOK_STATS_DELETED));
                    return Outcome::Changed;
                  });
      return;
    case FileBrowserAction::ResetReaderSettings:
      confirmThen(host, renderer, mappedInput, BookActions::confirmationHeading(StrId::STR_RESET_BOOK_READER_SETTINGS),
                  book, [&renderer](const std::string& path) {
                    if (!BookActions::resetBookReaderSettings(path))
                      LOG_ERR("BKACT", "Failed to reset reader settings for: %s", path.c_str());
                    else
                      toastAndWait(renderer, tr(STR_BOOK_READER_SETTINGS_RESET));
                    return Outcome::Changed;
                  });
      return;
    case FileBrowserAction::ResetReading:
      confirmThen(host, renderer, mappedInput, BookActions::confirmationHeading(StrId::STR_RESET_READING), book,
                  [&renderer, title = book.title](const std::string& path) {
                    if (!BookActions::resetReading(path, title))
                      LOG_ERR("BKACT", "Failed to reset reading for: %s", path.c_str());
                    else
                      toastAndWait(renderer, tr(STR_READING_RESET_DONE));
                    return Outcome::Changed;
                  });
      return;
    case FileBrowserAction::ToggleCompleted: {
      bool completed = false;
      if (BookActions::toggleBookCompleted(book.path, book.title, completed))
        toastAndWait(renderer, completed ? tr(STR_MARKED_FINISHED) : tr(STR_MARKED_UNFINISHED));
      host.onBookActionDone(book.path, Outcome::Changed);
      return;
    }
    case FileBrowserAction::ToggleAbandoned: {
      const bool abandoned = !BookOrbitBookStates::isAbandoned(book.path);
      if (BookOrbitBookStates::setAbandoned(book.path, abandoned))
        toastAndWait(renderer, abandoned ? tr(STR_MARKED_ABANDONED) : tr(STR_UNMARKED_ABANDONED));
      host.onBookActionDone(book.path, Outcome::Changed);
      return;
    }
    case FileBrowserAction::RateBook: {
      std::vector<std::string> options;
      options.reserve(6);
      options.emplace_back(tr(STR_NO_RATING));
      for (int stars = 1; stars <= 5; stars++) {
        char label[16];
        snprintf(label, sizeof(label), tr(STR_RATING_FORMAT), stars);
        options.emplace_back(label);
      }
      host.openBookDialog(
          makeUniqueNoThrow<OptionSelectionActivity>(renderer, mappedInput, "BookRatingSelect", StrId::STR_RATE_BOOK,
                                                     std::move(options), BookOrbitBookStates::rating(book.path)),
          [&host, path = book.path](const ActivityResult& selectionResult) {
            if (!selectionResult.isCancelled) {
              const auto* selection = std::get_if<OptionSelectionResult>(&selectionResult.data);
              if (selection != nullptr &&
                  !BookOrbitBookStates::setRating(path, static_cast<uint8_t>(selection->index))) {
                LOG_ERR("BKACT", "Failed to save the rating of: %s", path.c_str());
              }
            }
            host.onBookActionDone(path, Outcome::Changed);
          });
      return;
    }
    case FileBrowserAction::EpubRenderMode: {
      const uint8_t currentIndex =
          BookActions::epubRenderModeDisplayIndex(EpubReaderActivity::loadBookRenderMode(book.path));
      host.openBookDialog(
          makeUniqueNoThrow<OptionSelectionActivity>(renderer, mappedInput, "LibraryEpubRenderModeSelect",
                                                     StrId::STR_EPUB_RENDER_MODE, BookActions::epubRenderModeOptions(),
                                                     currentIndex),
          [&host, path = book.path](const ActivityResult& selectionResult) {
            if (!selectionResult.isCancelled) {
              const auto* selection = std::get_if<OptionSelectionResult>(&selectionResult.data);
              if (selection != nullptr && !EpubReaderActivity::saveBookRenderMode(
                                              path, BookActions::epubRenderModeForDisplayIndex(selection->index))) {
                LOG_ERR("BKACT", "Failed to save render mode for: %s", path.c_str());
              }
            }
            host.onBookActionDone(path, Outcome::Changed);
          });
      return;
    }
    case FileBrowserAction::RemoveFromRecents:
      promptRemoveFromRecents(host, renderer, mappedInput, book);
      return;
    case FileBrowserAction::SendNearby:
      activityManager.goToNearbyBookSend(book.path, false);
      return;
    case FileBrowserAction::PinFavorite:
    case FileBrowserAction::UnpinFavorite:
    case FileBrowserAction::PinBootFavorite:
    case FileBrowserAction::UnpinBootFavorite:
    case FileBrowserAction::UploadFolderProgress:
    case FileBrowserAction::SetSleepFolder:
    case FileBrowserAction::ClearSleepFolder:
    case FileBrowserAction::ViewBookmarks:
    case FileBrowserAction::ViewClippings:
    case FileBrowserAction::DeleteBookmarks:
    case FileBrowserAction::DeleteClippings:
    case FileBrowserAction::Rename:
      return;
  }
}

}  // namespace

void confirmDelete(Host& host, GfxRenderer& renderer, MappedInputManager& mappedInput, const RecentBook& book) {
  auto question =
      makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, tr(STR_DELETE_FILE_CONFIRM), book.title);
  if (question) question->setOptionLabels(StrId::STR_CANCEL, StrId::STR_DELETE);
  host.openBookDialog(std::move(question), [&host, path = book.path](const ActivityResult& res) {
    if (res.isCancelled) return;
    BookActions::clearFileMetadata(path);
    if (!Storage.remove(path.c_str())) {
      LOG_ERR("BKACT", "Failed to delete file: %s", path.c_str());
      return;
    }
    // A deleted book has nothing left to upload or pull.
    SyncPending::removePath(path);
    BookSyncFile::onDeleted(path);
    library::invalidateLibraryIndex();
    RECENT_BOOKS.removeByPath(path);
    host.onBookActionDone(path, Outcome::Deleted);
  });
}

RecentBook bookForPath(const std::string& path) {
  for (const RecentBook& recent : RECENT_BOOKS.getBooks())
    if (recent.path == path) return recent;
  RecentBook book;
  book.path = path;
  const size_t slash = path.find_last_of('/');
  book.title = slash == std::string::npos ? path : path.substr(slash + 1);
  return book;
}

void show(Host& host, GfxRenderer& renderer, MappedInputManager& mappedInput, const RecentBook& book,
          const bool ignoreInitialConfirmRelease) {
  const auto& recents = RECENT_BOOKS.getBooks();
  const bool isRecent = std::any_of(recents.begin(), recents.end(),
                                    [&book](const RecentBook& recent) { return recent.path == book.path; });
  std::vector<FileBrowserActionActivity::MenuItem> items =
      BookActions::buildBookActionItems(book.path, /*includeRemoveFromRecents=*/isRecent);
  // A BookOrbit book's abandoned mark and rating, which its sync shares with BookOrbit.
  if (FsHelpers::hasEpubExtension(book.path) && BookOrbitBookStates::isBookOrbitBook(book.path)) {
    if (!BookActions::isBookCompleted(book.path)) {
      items.push_back({FileBrowserAction::ToggleAbandoned, BookOrbitBookStates::isAbandoned(book.path)
                                                               ? StrId::STR_UNMARK_ABANDONED
                                                               : StrId::STR_MARK_ABANDONED});
    }
    items.push_back({FileBrowserAction::RateBook, StrId::STR_RATE_BOOK});
  }
  if (BookActions::canSendNearby(book.path)) {
    items.push_back({FileBrowserAction::SendNearby, StrId::STR_SEND_NEARBY_BOOK});
  }

  host.openBookDialog(makeUniqueNoThrow<FileBrowserActionActivity>(renderer, mappedInput, book.title, std::move(items),
                                                                   ignoreInitialConfirmRelease),
                      [&host, &renderer, &mappedInput, book](const ActivityResult& result) {
                        if (result.isCancelled) return;
                        const auto* actionResult = std::get_if<FileBrowserActionResult>(&result.data);
                        if (!actionResult) {
                          LOG_ERR("BKACT", "Book action result missing");
                          return;
                        }
                        run(host, renderer, mappedInput, book, static_cast<FileBrowserAction>(actionResult->action));
                      });
}

}  // namespace BookActionFlow
