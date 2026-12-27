#pragma once

#include <memory>
#include <string>
#include <vector>

#include "FileBrowserActionActivity.h"
#include "PendingOverlayResume.h"
#include "util/ReadingStatus.h"

class GfxRenderer;
class MappedInputManager;
class Activity;
class Epub;

namespace BookActions {

std::vector<FileBrowserActionActivity::MenuItem> buildBookActionItems(const std::string& fullPath,
                                                                      bool includeRemoveFromRecents);
bool hasClearableBookCache(const std::string& path);
// Drops what the card keeps for a book: its cache, bookmarks and highlights. The hash names
// the bookmarks and highlights and needs the file: once the file is deleted, pass the one
// BookContentId::contentHash() gave before.
void clearFileMetadata(const std::string& fullPath);
void clearFileMetadata(const std::string& fullPath, const std::string& contentHash);
bool clearBookCache(const std::string& fullPath);
bool deleteBookStats(const std::string& fullPath);
std::unique_ptr<Activity> createReadingStatsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                     const std::string& fullPath, const std::string& title);
bool resetBookReaderSettings(const std::string& fullPath);
std::vector<std::string> epubRenderModeOptions();
uint8_t epubRenderModeDisplayIndex(uint8_t renderMode);
uint8_t epubRenderModeForDisplayIndex(uint8_t displayIndex);
std::string confirmationHeading(StrId actionLabelId);
bool isBookCompleted(const std::string& fullPath);
// Read-only, log-quiet variant for list rows: never migrates cache folders or
// stats files, and skips books that have no cache folder.
bool isBookCompletedForList(const std::string& fullPath);
// Read-only status for list rows and the Library filter (same rules as above): Unknown for a
// format without reading statistics.
ReadingStatus readingStatusForList(const std::string& fullPath);
// The same status from an EPUB cache folder already resolved by the caller (empty when the
// book has none) and its completion flag.
ReadingStatus readingStatusForCache(const std::string& cachePath, bool finished);
bool isBookStatsTrackingEnabled(const std::string& fullPath);
bool toggleBookStatsTracking(const std::string& fullPath, bool& enabled);
bool toggleBookCompleted(const std::string& fullPath, const std::string& displayName, bool& completed);
// A finished book starts a new read: archives the finished one (ReadHistoryFile) and starts the
// statistics again (BookReadingStats::startNewRead). Does nothing for a book not finished. False,
// with nothing changed, when the finished read could not be archived.
bool startNewRead(const Epub& epub, const std::string& bookStateDir);
// Which read of the book this is: 1 for a first read, 2 after one "Read again", and so on.
int currentReadNumber(const std::string& fullPath);
// A finished mark that BookOrbit holds, applied without anybody's hand: no move to /Read and
// no new reading of the book, so a book BookOrbit unfinishes keeps its count in the finished
// books. finishedAt (epoch, 0 = now) dates a book it finishes. False when nothing was saved.
bool applyCompletedFromBookOrbit(const std::string& fullPath, bool completed, int64_t finishedAt);
// True when an EPUB has something "Reset reading" would undo: a saved position or the finished flag.
bool hasReadingToReset(const std::string& fullPath);
// "Reset reading" (and "Read again"): the book starts again from the beginning. Forgets the
// position (both homes and the shown percentage), any remote position kept for its next opening
// and its place in recents. A finished book starts a new read (startNewRead): its first read is
// archived, not erased. An unfinished one keeps its reading time, sessions and pages. Leaves a pending-reset record so
// the next BookOrbit sync of the book sends this device's position instead of offering the old one back
// (ReadingReset.h).
bool resetReading(const std::string& fullPath, const std::string& displayName);
void drawToast(const GfxRenderer& renderer, const char* msg, const char* detail = nullptr);
void showTouchscreenToast(const GfxRenderer& renderer);

}  // namespace BookActions
