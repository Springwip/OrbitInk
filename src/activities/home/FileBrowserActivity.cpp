#include "FileBrowserActivity.h"

#include <Arduino.h>
#include <Epub.h>
#include <FreeInkUIIcon.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <LibraryBuilder.h>
#include <Memory.h>
#include <SdCardFontSystem.h>
#include <Txt.h>
#include <Utf8.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <limits>

#include "BookActions.h"
#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "FileBrowserActionActivity.h"
#include "FilenameFontSystem.h"
#include "KOReaderCredentialStore.h"
#include "MappedInputManager.h"
#include "activities/boot_sleep/ImageFolderIndex.h"
#include "activities/network/StatsUploadActivity.h"
#include "activities/reader/EpubReaderActivity.h"
#include "activities/settings/SettingsActivity.h"
#include "activities/util/ConfirmationActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "activities/util/OptionSelectionActivity.h"
#include "components/CompactHeader.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/OrbitNavBar.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/UiAppHelpers.h"
#include "components/icons/listIcons.h"
#include "components/themes/minimal/MinimalTheme.h"
#include "fontIds.h"
#include "network/ReadingSyncUpload.h"
#include "sync/BookSyncFile.h"
#include "sync/SyncIds.h"
#include "sync/SyncPending.h"
#include "util/BookMoveUtils.h"
#include "util/DictionaryRegistry.h"
#include "util/FileBatchOps.h"

namespace fui = freeink::ui;

namespace {
constexpr unsigned long GO_HOME_MS = 1000;
constexpr unsigned long COMPLETED_FEEDBACK_MS = 1000;
constexpr int ROOT_HINT_GAP = 20;
constexpr size_t NAME_BUFFER_SIZE = 500;
constexpr fui::ActionId ACTION_ROW = 1;
constexpr fui::ActionId ACTION_DELETE = 4;
constexpr fui::ActionId ACTION_SETTINGS = 2;
constexpr fui::ActionId ACTION_SELECT_DIRECTORY = 3;
constexpr fui::ActionId ACTION_NAV = 5;
// Multi-select controls share one handler; the value names the control.
constexpr fui::ActionId ACTION_BATCH = 6;
constexpr int16_t BATCH_START = 0;
constexpr int16_t BATCH_ALL = 1;
constexpr int16_t BATCH_MOVE = 2;
constexpr int16_t BATCH_DELETE = 3;
// Selected names live on the heap; a folder of thousands of books does not need them all.
constexpr size_t MAX_SELECTION = 256;
// Entries a directory lists from RAM before the browser switches to its SD index. PSRAM
// boards hold ten times more: a large folder then scrolls without an index read per row,
// and hasHeapForFileEntryAppend() still stops the list early (falling back to the index).
constexpr size_t INDEX_THRESHOLD = 200;
constexpr size_t PSRAM_INDEX_THRESHOLD = 2000;
size_t indexThreshold() { return psramHeapAvailable() ? PSRAM_INDEX_THRESHOLD : INDEX_THRESHOLD; }
constexpr size_t MAX_VIRTUAL_LIST_ENTRIES = static_cast<size_t>(std::numeric_limits<int16_t>::max());
constexpr uint32_t FILE_BROWSER_APPEND_MIN_FREE_AFTER_ALLOC = 48U * 1024U;
constexpr uint32_t FILE_BROWSER_APPEND_MIN_MAX_ALLOC_AFTER_ALLOC = 16U * 1024U;

bool usesTwoLineFileBrowserRows() {
  return SETTINGS.fileBrowserDisplay == CrossPointSettings::FILE_BROWSER_DISPLAY_2_LINES;
}

bool equalsIgnoreCase(std::string_view a, std::string_view b) {
  if (a.length() != b.length()) return false;
  for (size_t i = 0; i < a.length(); ++i) {
    if (tolower(static_cast<unsigned char>(a[i])) != tolower(static_cast<unsigned char>(b[i]))) {
      return false;
    }
  }
  return true;
}

bool isDefaultSleepFolderPath(const std::string& path) {
  return equalsIgnoreCase(path, "/sleep") || equalsIgnoreCase(path, "/.sleep");
}

bool isSleepImageFile(const std::string& path) {
  return FsHelpers::hasBmpExtension(path) || FsHelpers::hasPngExtension(path);
}

// Boot screens draw directly with no PNG-overlay path, so only BMP is pinnable.
bool isBootImageFile(const std::string& path) { return FsHelpers::hasBmpExtension(path); }

bool isMacOSMetadataEntry(std::string_view filename) {
  return filename.rfind("._", 0) == 0 || filename == ".DS_Store" || filename == ".Spotlight-V100" ||
         filename == ".Trashes" || filename == ".fseventsd";
}

bool isWindowsMetadataEntry(std::string_view filename) {
  return equalsIgnoreCase(filename, "System Volume Information") || equalsIgnoreCase(filename, "$RECYCLE.BIN") ||
         equalsIgnoreCase(filename, "desktop.ini") || equalsIgnoreCase(filename, "Thumbs.db") ||
         equalsIgnoreCase(filename, "IndexerVolumeGuid") || equalsIgnoreCase(filename, "WPSettings.dat");
}

size_t estimateNextVectorCapacity(size_t size, size_t capacity) {
  if (size < capacity) {
    return capacity;
  }
  if (capacity == 0) {
    return 1;
  }
  return capacity * 2;
}

bool hasHeapForFileEntryAppend(const std::vector<std::string>& files, size_t entryLen) {
  const size_t nextCapacity = estimateNextVectorCapacity(files.size(), files.capacity());
  const uint32_t vectorGrowthBytes =
      (nextCapacity == files.capacity()) ? 0U : static_cast<uint32_t>(nextCapacity * sizeof(std::string));
  const uint32_t stringBytes = static_cast<uint32_t>(entryLen + 1);
  const uint32_t largestNeeded = std::max(vectorGrowthBytes, stringBytes);

  return ESP.getFreeHeap() >= vectorGrowthBytes + stringBytes + FILE_BROWSER_APPEND_MIN_FREE_AFTER_ALLOC &&
         ESP.getMaxAllocHeap() >= largestNeeded + FILE_BROWSER_APPEND_MIN_MAX_ALLOC_AFTER_ALLOC;
}

bool hasFileMetadata(const std::string& path) {
  return FsHelpers::hasEpubExtension(path) || FsHelpers::hasTxtExtension(path) || FsHelpers::hasMarkdownExtension(path);
}

bool isSupportedBrowserFile(std::string_view filename) {
  return FsHelpers::hasEpubExtension(filename) || FsHelpers::hasTxtExtension(filename) ||
         FsHelpers::hasMarkdownExtension(filename) || FsHelpers::hasBmpExtension(filename) ||
         FsHelpers::hasPngExtension(filename);
}

bool acceptCommon(const char* name, bool isDir) {
  if (isMacOSMetadataEntry(name) || isWindowsMetadataEntry(name) || (!SETTINGS.showHiddenFiles && name[0] == '.')) {
    return false;
  }
  return isDir || isSupportedBrowserFile(name);
}

bool acceptFirmware(const char* name, bool isDir) {
  if (isMacOSMetadataEntry(name) || isWindowsMetadataEntry(name) || (!SETTINGS.showHiddenFiles && name[0] == '.')) {
    return false;
  }
  return isDir || FsHelpers::checkFileExtension(std::string_view{name}, ".bin");
}

bool acceptDirectory(const char* name, const bool isDir) {
  return isDir && !isMacOSMetadataEntry(name) && !isWindowsMetadataEntry(name) &&
         (SETTINGS.showHiddenFiles || name[0] != '.');
}

std::string buildFullPath(std::string basepath, const std::string& entry) {
  if (basepath.back() != '/') basepath += "/";
  return basepath + entry;
}

std::string normalizeDirectoryPath(std::string path) {
  while (path.length() > 1 && path.back() == '/') {
    path.pop_back();
  }
  return path;
}

bool isSleepFolderPreferencePath(const std::string& path) { return !path.empty() && !isDefaultSleepFolderPath(path); }

bool containsHiddenPathSegment(const std::string& path) {
  if (path.empty()) return false;
  size_t segmentStart = (path.front() == '/') ? 1 : 0;
  while (segmentStart < path.length()) {
    const size_t segmentEnd = path.find('/', segmentStart);
    if (segmentStart < path.length() && path[segmentStart] == '.') {
      return true;
    }
    if (segmentEnd == std::string::npos) {
      break;
    }
    segmentStart = segmentEnd + 1;
  }
  return false;
}

void collectMetadataPathsRecursively(const std::string& dirPath, std::vector<std::string>& paths) {
  auto dir = Storage.open(dirPath.c_str());
  if (!dir || !dir.isDirectory()) {
    LOG_ERR("FileBrowser", "Failed to scan directory metadata before delete: %s", dirPath.c_str());
    return;
  }

  char name[256];
  for (auto file = dir.openNextFile(); file; file = dir.openNextFile()) {
    file.getName(name, sizeof(name));
    const std::string childPath = buildFullPath(dirPath, name);
    if (file.isDirectory()) {
      collectMetadataPathsRecursively(childPath, paths);
    } else if (hasFileMetadata(childPath)) {
      paths.push_back(childPath);
    }
    file.close();
  }
  dir.close();
}

std::string getFileName(std::string filename);
std::string getFileExtension(const std::string& filename);
}  // namespace

FileBrowserActivity::FileBrowserActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                         std::string initialPath, const Mode mode)
    : Activity("FileBrowser", renderer, mappedInput),
      mode(mode),
      basepath(initialPath.empty() ? "/" : std::move(initialPath)),
      uiTarget(makeUiTarget(renderer)),
      app(uiTarget, uiTarget.deviceContext()) {}

bool FileBrowserActivity::loadFilesIntoVector(size_t cap, bool& overflow) {
  files.clear();
  overflow = false;

  auto root = Storage.open(basepath.c_str());
  if (!root || !root.isDirectory()) {
    if (root) {
      root.close();
    }
    return false;
  }

  root.rewindDirectory();

  if (!fileNameBuffer) {
    LOG_ERR("FileBrowser", "fileNameBuffer not allocated");
    root.close();
    return false;
  }

  const auto accept =
      mode == Mode::PickFirmware ? acceptFirmware : (mode == Mode::PickDirectory ? acceptDirectory : acceptCommon);

  files.reserve(std::min<size_t>(cap, INDEX_THRESHOLD));
  for (auto file = root.openNextFile(); file; file = root.openNextFile()) {
    file.getName(fileNameBuffer.get(), NAME_BUFFER_SIZE);
    const bool isDir = file.isDirectory();
    if (!accept(fileNameBuffer.get(), isDir)) {
      file.close();
      continue;
    }

    if (files.size() >= cap) {
      overflow = true;
      file.close();
      break;
    }

    size_t entryLen = std::strlen(fileNameBuffer.get());
    if (isDir) {
      if (entryLen + 1 >= NAME_BUFFER_SIZE) {
        LOG_ERR("FileBrowser", "Skipping oversized directory entry: %s", fileNameBuffer.get());
        file.close();
        continue;
      }
      fileNameBuffer[entryLen++] = '/';
      fileNameBuffer[entryLen] = '\0';
    }

    if (!hasHeapForFileEntryAppend(files, entryLen)) {
      if (cap > INDEX_THRESHOLD && files.size() >= INDEX_THRESHOLD) {
        // Past what a C3 lists from RAM: let the index take over, as on the C3.
        LOG_INF("FileBrowser", "Low heap after %u entries; using the index", static_cast<unsigned>(files.size()));
        overflow = true;
        file.close();
        break;
      }
      fileListMemoryLimited = true;
      LOG_ERR("FileBrowser", "Low heap while loading %s (entries=%u free=%u maxAlloc=%u)", basepath.c_str(),
              static_cast<unsigned>(files.size()), ESP.getFreeHeap(), ESP.getMaxAllocHeap());
      file.close();
      root.close();
      files.clear();
      return true;
    }

    files.emplace_back(fileNameBuffer.get());
    file.close();
  }
  if (FsHelpers::directoryIterationFailed(root)) {
    LOG_ERR("FileBrowser", "Directory listing failed before EOF: %s", basepath.c_str());
    fileListReadFailed = true;
    files.clear();
    root.close();
    return false;
  }
  root.close();
  return true;
}

void FileBrowserActivity::loadFiles() {
  RenderLock lock(*this);
  loadFilesLocked();
}

bool FileBrowserActivity::isFinishedBook(const std::string& entry, const std::string& fullPath) {
  if (mode != Mode::Books || entry.empty() || UITheme::getFileIcon(entry) != UIIcon::Book) return false;
  const auto key = static_cast<uint32_t>(std::hash<std::string>{}(fullPath));
  bool finished = false;
  if (finishedCache.lookup(key, finished)) return finished;
  finished = BookActions::isBookCompletedForList(fullPath);
  finishedCache.store(key, finished);
  return finished;
}

void FileBrowserActivity::onFrontlightPanelClosed() {
  // The panel's Reading Stats page can set or clear a book's finished date.
  markFinishedRowsStale();
  requestUpdate();
}

void FileBrowserActivity::loadFilesLocked() {
  swipeDelete.close();
  // Keys are full paths, so entries stay true across a reload of the same directory;
  // what changes a book's status (ToggleCompleted, stats, the frontlight panel) marks
  // the rows stale itself.
  if (finishedCacheDirectory != basepath) {
    markFinishedRowsStale();
    finishedCacheDirectory = basepath;
  }
  usingIndex = false;
  clearIndexNameCache();
  fileListMemoryLimited = false;
  fileListReadFailed = false;
  if (fileIndex) fileIndex->close();

  bool overflow = false;
  if (!loadFilesIntoVector(indexThreshold(), overflow)) {
    return;
  }

  if (!overflow || fileListMemoryLimited) {
    FsHelpers::sortFileList(files);
    return;
  }

  files.clear();
  files.shrink_to_fit();

  if (!fileIndex) fileIndex = makeUniqueNoThrow<FileIndex>();
  if (!indexEntry) indexEntry = makeUniqueNoThrow<FileIndex::Entry>();
  if (fileIndex && indexEntry) {
    GUI.drawPopup(renderer, tr(STR_LOADING));

    const auto accept =
        mode == Mode::PickFirmware ? acceptFirmware : (mode == Mode::PickDirectory ? acceptDirectory : acceptCommon);
    if (fileIndex->open(basepath.c_str(), accept)) {
      usingIndex = true;
      return;
    }
    if (fileIndex->directoryReadFailed()) {
      LOG_ERR("FileBrowser", "index scan failed before EOF: %s", basepath.c_str());
      fileListReadFailed = true;
      files.clear();
      return;
    }
  } else {
    LOG_ERR("FileBrowser", "index alloc failed");
  }

  LOG_ERR("FileBrowser", "index unavailable for %s; showing first %u entries", basepath.c_str(),
          static_cast<unsigned>(INDEX_THRESHOLD));
  overflow = false;
  loadFilesIntoVector(INDEX_THRESHOLD, overflow);
  FsHelpers::sortFileList(files);
}

size_t FileBrowserActivity::entryCount() const {
  return usingIndex && fileIndex ? fileIndex->totalCount() : files.size();
}

void FileBrowserActivity::clearIndexNameCache() {
  for (size_t i = 0; i < INDEX_ROW_CACHE_SIZE; i++) {
    indexCachedRows[i] = SIZE_MAX;
    indexCachedNames[i].clear();
  }
}

const char* FileBrowserActivity::entryNameAt(size_t row) {
  if (!usingIndex) {
    return files[row].c_str();
  }

  const size_t cacheSlot = row % INDEX_ROW_CACHE_SIZE;
  if (indexCachedRows[cacheSlot] != row) {
    if (!fileIndex || !indexEntry || !fileIndex->entryAt(row, *indexEntry)) {
      LOG_ERR("FileBrowser", "index read failed at row %u", static_cast<unsigned>(row));
      indexCachedRows[cacheSlot] = SIZE_MAX;
      indexCachedNames[cacheSlot] = "?";
      return indexCachedNames[cacheSlot].c_str();
    }

    indexCachedNames[cacheSlot].assign(indexEntry->name);
    if (indexEntry->isDir) indexCachedNames[cacheSlot] += '/';
    indexCachedRows[cacheSlot] = row;
  }
  return indexCachedNames[cacheSlot].c_str();
}

PendingOverlayResume FileBrowserActivity::syncReturnResume() const {
  PendingOverlayResume resume;
  resume.origin = PendingOverlayOrigin::FileBrowser;
  resume.fileBrowserPath = basepath;
  resume.selectedIndex = static_cast<int32_t>(selectorIndex);
  resume.scrollPosition = topIndex;
  return resume;
}

bool FileBrowserActivity::handleFrontlightPanelResult(const FrontlightPanelResult& result) {
  if (mode == Mode::Books && result.action == FrontlightPanelAction::SyncProgress && KOREADER_STORE.hasCredentials() &&
      FsHelpers::hasEpubExtension(result.bookPath) && Storage.exists(result.bookPath.c_str())) {
    APP_STATE.setPendingOverlayResume(syncReturnResume());
  }
  return Activity::handleFrontlightPanelResult(result);
}

void FileBrowserActivity::onEnter() {
  redrawTouches.reset();
  {
    RenderLock lock(*this);
    filenameFontSystem.ensureLoaded(renderer);
  }

  Activity::onEnter();

  PendingOverlayResume resume;
  const bool restoreSyncReturn = APP_STATE.pendingOverlayResume.origin == PendingOverlayOrigin::FileBrowser &&
                                 APP_STATE.consumePendingOverlayResume(resume);

  fileNameBuffer = makeUniqueNoThrow<char[]>(NAME_BUFFER_SIZE);
  if (!fileNameBuffer) {
    LOG_ERR("FileBrowser", "name buffer alloc failed (%u bytes)", static_cast<unsigned>(NAME_BUFFER_SIZE));
    fileListMemoryLimited = true;
    requestUpdate();
    return;
  }

  selectorIndex = 0;
  showFileSelection = true;

  // If Confirm was held while this activity opened (typical when launched from a menu), ignore
  // its release — otherwise we'd immediately auto-open whatever is at index 0.
  lockNextConfirmRelease = mappedInput.isPressed(MappedInputManager::Button::Confirm);

  auto root = Storage.open(basepath.c_str());
  if (!root) {
    basepath = "/";
    loadFiles();
    requestUpdate();
    return;
  }

  const bool rootIsDirectory = root.isDirectory();
  root.close();

  if (!rootIsDirectory) {
    lockLongPressBack = mappedInput.isPressed(MappedInputManager::Button::Back);

    const std::string oldPath = basepath;
    basepath = FsHelpers::extractFolderPath(basepath);
    loadFiles();

    const auto pos = oldPath.find_last_of('/');
    const std::string fileName = oldPath.substr(pos + 1);
    selectorIndex = findEntry(fileName);
  } else {
    loadFiles();
  }

  uiReady = false;
  visibleRows = 1;
  topIndex = followListSelection(static_cast<int>(selectorIndex), 0, visibleRows, static_cast<int>(entryCount()));
  if (restoreSyncReturn && resume.fileBrowserPath == basepath) {
    const int count = static_cast<int>(entryCount());
    selectorIndex = static_cast<size_t>(std::clamp<int>(resume.selectedIndex, 0, std::max(0, count - 1)));
    topIndex = std::clamp<int>(resume.scrollPosition, 0, std::max(0, count - 1));
  }
  listNav.reset(static_cast<int>(selectorIndex));
  listNav.top = topIndex;
  listNav.visibleRows = visibleRows;
  applySharedUiTheme(app, uiTarget);
  app.on(ACTION_ROW, &FileBrowserActivity::onRowEvent, this);
  app.on(ACTION_DELETE, &FileBrowserActivity::onDeleteEvent, this);
  app.on(ACTION_SETTINGS, &FileBrowserActivity::onSettingsEvent, this);
  app.on(ACTION_SELECT_DIRECTORY, &FileBrowserActivity::onSelectDirectoryEvent, this);
  app.on(ACTION_NAV, &FileBrowserActivity::onNavEvent, this);
  app.on(ACTION_BATCH, &FileBrowserActivity::onBatchEvent, this);
  app.setScreen(&FileBrowserActivity::listScreen, this);
  requestUpdate();
}

void FileBrowserActivity::onExit() {
  Activity::onExit();
  files.clear();
  fileNameBuffer.reset();
  fileIndex.reset();
  indexEntry.reset();
  clearIndexNameCache();
  usingIndex = false;
}

bool FileBrowserActivity::isEntrySelected(const std::string& entry) const {
  return std::find(selectedEntries.begin(), selectedEntries.end(), entry) != selectedEntries.end();
}

bool FileBrowserActivity::entrySelectable(const std::string& entry) const {
  return !entry.empty() && !filebatch::isUntouchable(normalizeDirectoryPath(buildFullPath(basepath, entry)));
}

bool FileBrowserActivity::folderAllowsSelection() const {
  // Hidden and system folders (.orbitink holds settings, credentials, sync data and caches)
  // refuse every batch: nothing in them could be ticked, so selection is not offered there.
  return basepath == "/" || !filebatch::isUntouchable(normalizeDirectoryPath(basepath));
}

void FileBrowserActivity::enterSelection(const std::string& firstEntry) {
  if (mode != Mode::Books || !folderAllowsSelection()) return;
  {
    RenderLock lock(*this);
    swipeDelete.close();
    selecting = true;
    selectedEntries.clear();
    if (entrySelectable(firstEntry)) selectedEntries.push_back(firstEntry);
  }
  requestUpdate();
}

void FileBrowserActivity::leaveSelection() {
  {
    RenderLock lock(*this);
    selecting = false;
    selectedEntries.clear();
    selectedEntries.shrink_to_fit();
  }
  requestUpdate();
}

void FileBrowserActivity::toggleEntrySelection(const size_t row) {
  {
    RenderLock lock(*this);
    if (row >= entryCount()) return;
    const std::string entry = entryNameAt(row);
    if (!entrySelectable(entry)) return;
    const auto found = std::find(selectedEntries.begin(), selectedEntries.end(), entry);
    if (found != selectedEntries.end()) {
      selectedEntries.erase(found);
    } else if (selectedEntries.size() < MAX_SELECTION) {
      selectedEntries.push_back(entry);
    } else {
      LOG_ERR("FileBrowser", "Selection is limited to %u items", static_cast<unsigned>(MAX_SELECTION));
    }
  }
  requestUpdate();
}

bool FileBrowserActivity::allSelected() {
  size_t selectable = 0;
  const size_t count = entryCount();
  for (size_t i = 0; i < count && selectable <= selectedEntries.size(); ++i) {
    if (entrySelectable(entryNameAt(i))) selectable++;
  }
  return selectable > 0 && selectable == selectedEntries.size();
}

void FileBrowserActivity::toggleSelectAll() {
  {
    RenderLock lock(*this);
    if (allSelected()) {
      selectedEntries.clear();
    } else {
      selectedEntries.clear();
      const size_t count = entryCount();
      selectedEntries.reserve(std::min(count, MAX_SELECTION));
      for (size_t i = 0; i < count && selectedEntries.size() < MAX_SELECTION; ++i) {
        const std::string entry = entryNameAt(i);
        if (entrySelectable(entry)) selectedEntries.push_back(entry);
      }
    }
  }
  requestUpdate();
}

std::vector<std::string> FileBrowserActivity::selectedPaths() const {
  std::vector<std::string> paths;
  paths.reserve(selectedEntries.size());
  for (const auto& entry : selectedEntries) paths.push_back(normalizeDirectoryPath(buildFullPath(basepath, entry)));
  return paths;
}

void FileBrowserActivity::showSelectionMenu(const bool ignoreInitialConfirmRelease) {
  std::vector<FileBrowserActionActivity::MenuItem> items;
  if (!selectedEntries.empty()) {
    items.push_back({FileBrowserAction::MoveSelection, StrId::STR_FILES_MOVE});
    items.push_back({FileBrowserAction::DeleteSelection, StrId::STR_DELETE});
  }
  items.push_back(
      {FileBrowserAction::SelectAll, allSelected() ? StrId::STR_FILES_SELECT_NONE : StrId::STR_FILES_SELECT_ALL});
  items.push_back({FileBrowserAction::CancelSelection, StrId::STR_FILES_CANCEL_SELECTION});
  startActivityForResult(
      std::make_unique<FileBrowserActionActivity>(renderer, mappedInput, tr(STR_FILES_SELECT), std::move(items),
                                                  ignoreInitialConfirmRelease),
      [this](const ActivityResult& result) {
        longPressConfirmHandled = false;
        if (result.isCancelled) return;
        switch (static_cast<FileBrowserAction>(std::get<FileBrowserActionResult>(result.data).action)) {
          case FileBrowserAction::MoveSelection:
            moveSelectionTo();
            return;
          case FileBrowserAction::DeleteSelection:
            deleteSelection();
            return;
          case FileBrowserAction::SelectAll:
            toggleSelectAll();
            return;
          case FileBrowserAction::CancelSelection:
            leaveSelection();
            return;
          default:
            return;
        }
      });
}

void FileBrowserActivity::showBatchResult(const StrId format, const filebatch::Outcome& outcome, const size_t total) {
  char message[64];
  snprintf(message, sizeof(message), I18n::getInstance().get(format), static_cast<int>(outcome.done),
           static_cast<int>(total));
  // Whatever did not go says why, one line per reason.
  std::string detail;
  const auto explain = [&detail](const uint16_t count, const char* reasonFormat) {
    if (count == 0) return;
    char line[160];
    snprintf(line, sizeof(line), reasonFormat, static_cast<int>(count));
    if (!detail.empty()) detail += ' ';
    detail += line;
  };
  // Only hidden and system items are refused by a delete; a move has more reasons.
  explain(outcome.skipped, format == StrId::STR_FILES_DELETED_FORMAT ? tr(STR_FILES_DELETE_LEFT_FORMAT)
                                                                     : tr(STR_FILES_LEFT_IN_PLACE_FORMAT));
  explain(outcome.partial, tr(STR_FILES_PARTIAL_FORMAT));
  explain(outcome.failed, tr(STR_FILES_FAILED_FORMAT));
  {
    RenderLock lock(*this);
    selecting = false;
    selectedEntries.clear();
    selectedEntries.shrink_to_fit();
    loadFilesLocked();
    selectorIndex = entryCount() == 0 ? 0 : std::min(selectorIndex, entryCount() - 1);
    BookActions::drawToast(renderer, message, detail.empty() ? nullptr : detail.c_str());
  }
  delay(detail.empty() ? 1200 : 3500);
  requestUpdate(true);
}

void FileBrowserActivity::moveSelectionTo() {
  if (selectedEntries.empty()) return;
  auto picker = makeUniqueNoThrow<FileBrowserActivity>(renderer, mappedInput, basepath, Mode::PickDirectory);
  if (!picker) {
    LOG_ERR("FileBrowser", "Cannot allocate the destination picker");
    return;
  }
  picker->setPickerLabels(StrId::STR_FILES_MOVE_TO, StrId::STR_FILES_MOVE_HERE);
  startActivityForResult(std::move(picker), [this](const ActivityResult& result) {
    const auto* picked = std::get_if<FilePathResult>(&result.data);
    if (result.isCancelled || !picked) {
      requestUpdate();
      return;
    }
    const std::string destination = picked->path.empty() ? "/" : normalizeDirectoryPath(picked->path);
    const std::vector<std::string> paths = selectedPaths();
    if (filebatch::checkDestination(paths, normalizeDirectoryPath(basepath), destination) !=
        filebatch::Destination::Ok) {
      {
        RenderLock lock(*this);
        BookActions::drawToast(renderer, tr(STR_FILES_CANNOT_MOVE_HERE));
      }
      delay(1200);
      requestUpdate(true);
      return;
    }
    {
      RenderLock lock(*this);
      BookActions::drawToast(renderer, tr(STR_FILES_MOVING));
    }
    // Each file goes through the same state-preserving rename as Rename and the web
    // portal's Move: reading position, stats, bookmarks, BookOrbit ids and series.
    const auto moveKeepingState = [](const std::string& from, const std::string& to, void*) {
      const auto migration = BookMoveUtils::renameFilePreservingBookState(from, to);
      if (migration != BookMoveUtils::RenameMigrationResult::Success &&
          migration != BookMoveUtils::RenameMigrationResult::KeepRenamed) {
        return false;
      }
      ImageFolderIndex::invalidateForPath(from.c_str());
      ImageFolderIndex::invalidateForPath(to.c_str());
      sdFontSystem.markRegistryDirtyForPath(from.c_str());
      sdFontSystem.markRegistryDirtyForPath(to.c_str());
      return true;
    };
    const auto outcome = filebatch::moveItems(paths, destination, moveKeepingState, nullptr);
    library::invalidateLibraryIndex();
    dictionaryRegistry.markDirty();
    // A sleep folder that moved whole keeps being the sleep folder.
    for (const auto& path : paths) {
      if (!isPreferredSleepFolder(path) || Storage.exists(path.c_str())) continue;
      const std::string moved = (destination == "/" ? "" : destination) + path.substr(path.find_last_of('/'));
      if (Storage.exists(moved.c_str())) setPreferredSleepFolder(moved);
    }
    showBatchResult(StrId::STR_FILES_MOVED_FORMAT, outcome, paths.size());
  });
}

void FileBrowserActivity::deleteSelection() {
  if (selectedEntries.empty()) return;
  std::string heading;
  std::string body;
  // A selected folder hides what it holds: the confirmation says how many books go with it.
  const bool withFolder = std::any_of(selectedEntries.begin(), selectedEntries.end(),
                                      [](const std::string& entry) { return entry.back() == '/'; });
  bool capped = false;
  const auto isBook = [](const std::string& name) {
    return FsHelpers::hasEpubExtension(name) || FsHelpers::hasTxtExtension(name) ||
           FsHelpers::hasMarkdownExtension(name);
  };
  const size_t books = withFolder ? filebatch::countBooks(selectedPaths(), isBook, capped) : 0;
  char text[192];
  if (selectedEntries.size() == 1) {
    heading = tr(STR_DELETE_ITEM_CONFIRM);
    body = selectedEntries.front();
    if (body.back() == '/') body.pop_back();
    // 0 books: the name alone; 1, N, or a folder too large to count.
    if (withFolder && (books > 0 || capped)) {
      if (capped) {
        snprintf(text, sizeof(text), "%s", tr(STR_FILES_LARGE_FOLDER));
      } else if (books == 1) {
        snprintf(text, sizeof(text), "%s", tr(STR_FILES_ONE_BOOK));
      } else {
        snprintf(text, sizeof(text), tr(STR_FILES_BOOKS_COUNT_FORMAT), static_cast<int>(books));
      }
      body += std::string(" (") + text + ")";
    }
  } else {
    snprintf(text, sizeof(text), tr(STR_FILES_DELETE_COUNT_CONFIRM_FORMAT), static_cast<int>(selectedEntries.size()));
    heading = text;
    if (withFolder && capped) {
      body = tr(STR_FILES_DELETE_LARGE_FOLDER_BODY);
    } else if (withFolder && books == 1) {
      body = tr(STR_FILES_DELETE_ONE_BOOK_BODY);
    } else if (withFolder && books > 1) {
      snprintf(text, sizeof(text), tr(STR_FILES_DELETE_BOOKS_BODY_FORMAT), static_cast<int>(books));
      body = text;
    } else {
      body = tr(STR_FILES_DELETE_COUNT_BODY);
    }
  }
  startActivityForResult(std::make_unique<ConfirmationActivity>(renderer, mappedInput, heading, body),
                         [this](const ActivityResult& res) {
                           if (res.isCancelled) {
                             requestUpdate();
                             return;
                           }
                           {
                             RenderLock lock(*this);
                             BookActions::drawToast(renderer, tr(STR_FILES_DELETING));
                           }
                           const std::vector<std::string> paths = selectedPaths();
                           const auto deleteOne = [](const std::string& path, const bool directory, void* ctx) {
                             auto* self = static_cast<FileBrowserActivity*>(ctx);
                             return directory ? self->deleteDirectoryNow(path) : self->deleteFileNow(path);
                           };
                           const auto outcome = filebatch::deleteItems(paths, deleteOne, this);
                           showBatchResult(StrId::STR_FILES_DELETED_FORMAT, outcome, paths.size());
                         });
}

#ifdef SIMULATOR
void FileBrowserActivity::simulatorOpenFolder(const std::string& path) {
  {
    RenderLock lock(*this);
    basepath = path;
    loadFilesLocked();
    selectorIndex = 0;
    topIndex = 0;
  }
  requestUpdate();
}
#endif

void FileBrowserActivity::onBatchEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<FileBrowserActivity*>(user);
  self->app.clearTapFlash();
  switch (event.value) {
    case BATCH_START: {
      std::string first;
      self->enterSelection(first);
      return;
    }
    case BATCH_ALL:
      self->toggleSelectAll();
      return;
    case BATCH_MOVE:
      self->moveSelectionTo();
      return;
    case BATCH_DELETE:
      self->deleteSelection();
      return;
    default:
      return;
  }
}

bool FileBrowserActivity::deleteFileNow(const std::string& fullPath) {
  library::invalidateLibraryIndex();
  BookActions::clearFileMetadata(fullPath);
  if (!Storage.remove(fullPath.c_str())) {
    LOG_ERR("FileBrowser", "Failed to delete file: %s", fullPath.c_str());
    return false;
  }
  // A deleted book has nothing left to upload or pull.
  SyncPending::removePath(fullPath);
  BookSyncFile::onDeleted(fullPath);
  ImageFolderIndex::invalidateForPath(fullPath.c_str());
  sdFontSystem.markRegistryDirtyForPath(fullPath.c_str());
  dictionaryRegistry.markDirty();  // Settings keeps its dictionary scan otherwise

  if (isPinnedSleepFavorite(fullPath)) {
    unpinSleepFavorite();
  }
  if (isPinnedBootFavorite(fullPath)) {
    unpinBootFavorite();
  }
  return true;
}

bool FileBrowserActivity::deleteDirectoryNow(const std::string& dirPath) {
  std::vector<std::string> metadataPaths;
  collectMetadataPathsRecursively(dirPath, metadataPaths);

  library::invalidateLibraryIndex();
  if (!Storage.removeDir(dirPath.c_str())) {
    LOG_ERR("FileBrowser", "Failed to delete directory: %s", dirPath.c_str());
    return false;
  }
  ImageFolderIndex::invalidateForPath(dirPath.c_str());
  sdFontSystem.markRegistryDirtyForPath(dirPath.c_str());
  dictionaryRegistry.markDirty();

  // One id-map rewrite for the whole folder, not one per book.
  SyncIds::removeUnder(dirPath);
  for (const auto& metadataPath : metadataPaths) {
    BookActions::clearFileMetadata(metadataPath);
    SyncPending::removePath(metadataPath);
  }

  const std::string favoritePrefix = dirPath + "/";
  if (!APP_STATE.favoriteSleepImagePath.empty() && APP_STATE.favoriteSleepImagePath.rfind(favoritePrefix, 0) == 0) {
    unpinSleepFavorite();
  }
  if (!APP_STATE.favoriteBootImagePath.empty() && APP_STATE.favoriteBootImagePath.rfind(favoritePrefix, 0) == 0) {
    unpinBootFavorite();
  }
  if (isPreferredSleepFolder(dirPath)) {
    clearPreferredSleepFolder();
  }
  return true;
}

void FileBrowserActivity::reloadAfterChange() {
  {
    // The render task reads the file list and base path while it builds the
    // FreeInkUI rows. Do not replace their backing strings mid-build.
    RenderLock lock(*this);
    loadFilesLocked();
    if (entryCount() == 0) {
      selectorIndex = 0;
    } else if (selectorIndex >= entryCount()) {
      selectorIndex = entryCount() - 1;
    }
  }
  requestUpdate(true);
}

void FileBrowserActivity::promptDeleteFile(const std::string& fullPath, const std::string& entry) {
  auto handler = [this, fullPath](const ActivityResult& res) {
    if (res.isCancelled) {
      return;
    }
    if (deleteFileNow(fullPath)) reloadAfterChange();
  };

  const std::string heading = tr(STR_DELETE_FILE_CONFIRM);
  startActivityForResult(std::make_unique<ConfirmationActivity>(renderer, mappedInput, heading, entry), handler);
}

void FileBrowserActivity::promptDeleteDirectory(const std::string& fullPath, const std::string& entry,
                                                const bool ignoreInitialConfirmRelease) {
  const std::string dirPath = normalizeDirectoryPath(fullPath);
  auto handler = [this, dirPath](const ActivityResult& res) {
    longPressConfirmHandled = false;
    if (res.isCancelled) {
      return;
    }
    if (deleteDirectoryNow(dirPath)) reloadAfterChange();
  };

  const std::string heading = tr(STR_DELETE_ITEM_CONFIRM);
  startActivityForResult(
      std::make_unique<ConfirmationActivity>(renderer, mappedInput, heading, entry, ignoreInitialConfirmRelease),
      handler);
}

void FileBrowserActivity::showDirectoryActionMenu(const std::string& entry, bool ignoreInitialConfirmRelease) {
  const std::string fullPath = normalizeDirectoryPath(buildFullPath(basepath, entry));
  const bool useDefaultFolders = isDefaultSleepFolderPath(fullPath) || isPreferredSleepFolder(fullPath);
  std::vector<FileBrowserActionActivity::MenuItem> items;
  items.push_back({useDefaultFolders ? FileBrowserAction::ClearSleepFolder : FileBrowserAction::SetSleepFolder,
                   useDefaultFolders ? StrId::STR_USE_DEFAULT_SLEEP_FOLDERS : StrId::STR_SET_AS_SLEEP_FOLDER});
  if (ReadingSyncUpload::syncEntriesOffered()) {
    items.push_back({FileBrowserAction::UploadFolderProgress, StrId::STR_FOLDER_SYNC});
  }
  items.push_back({FileBrowserAction::Delete, StrId::STR_DELETE});
  if (entrySelectable(entry)) items.push_back({FileBrowserAction::SelectItems, StrId::STR_FILES_SELECT});

  startActivityForResult(std::make_unique<FileBrowserActionActivity>(renderer, mappedInput, getFileName(entry),
                                                                     std::move(items), ignoreInitialConfirmRelease),
                         [this, fullPath, entry](const ActivityResult& result) {
                           longPressConfirmHandled = false;
                           if (result.isCancelled) {
                             return;
                           }

                           const auto action =
                               static_cast<FileBrowserAction>(std::get<FileBrowserActionResult>(result.data).action);
                           switch (action) {
                             case FileBrowserAction::UploadFolderProgress: {
                               auto upload = makeUniqueNoThrow<StatsUploadActivity>(renderer, mappedInput, fullPath);
                               if (!upload) {
                                 LOG_ERR("ReadingSync", "Cannot allocate folder upload activity");
                                 return;
                               }
                               activityManager.replaceActivity(std::move(upload));
                               return;
                             }
                             case FileBrowserAction::Delete:
                               promptDeleteDirectory(fullPath, entry);
                               return;
                             case FileBrowserAction::SetSleepFolder:
                               setPreferredSleepFolder(fullPath);
                               return;
                             case FileBrowserAction::ClearSleepFolder:
                               clearPreferredSleepFolder();
                               return;
                             case FileBrowserAction::SyncProgress:
                             case FileBrowserAction::DeleteCache:
                             case FileBrowserAction::ToggleBookStatsTracking:
                             case FileBrowserAction::ReadingStats:
                             case FileBrowserAction::DeleteStats:
                             case FileBrowserAction::ToggleCompleted:
                             case FileBrowserAction::ResetReading:
                             case FileBrowserAction::ToggleAbandoned:
                             case FileBrowserAction::RateBook:
                             case FileBrowserAction::RemoveFromRecents:
                             case FileBrowserAction::PinFavorite:
                             case FileBrowserAction::UnpinFavorite:
                             case FileBrowserAction::PinBootFavorite:
                             case FileBrowserAction::UnpinBootFavorite:
                             case FileBrowserAction::ViewBookmarks:
                             case FileBrowserAction::ViewClippings:
                             case FileBrowserAction::DeleteBookmarks:
                             case FileBrowserAction::DeleteClippings:
                             case FileBrowserAction::EpubRenderMode:
                             case FileBrowserAction::ResetReaderSettings:
                             case FileBrowserAction::SendNearby:
                             case FileBrowserAction::Rename:
                               return;
                             case FileBrowserAction::SelectItems:
                               enterSelection(entry);
                               return;
                             default:
                               return;
                           }
                         });
}

void FileBrowserActivity::pinSleepFavorite(const std::string& fullPath) {
  APP_STATE.favoriteSleepImagePath = fullPath;
  if (!APP_STATE.saveToFile()) {
    LOG_ERR("FileBrowser", "Failed to save favorite sleep image path: %s", fullPath.c_str());
    return;
  }
  LOG_INF("FileBrowser", "Pinned favorite sleep image: %s", fullPath.c_str());

  // PNG sleep images only render in Page Overlay mode, so make selecting one
  // from the File Browser immediately usable.
  if (FsHelpers::hasPngExtension(fullPath) && SETTINGS.sleepScreen != CrossPointSettings::SLEEP_SCREEN_MODE::OVERLAY &&
      SETTINGS.sleepScreen != CrossPointSettings::COVER_OVERLAY) {
    SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::OVERLAY;
    if (!SETTINGS.saveToFile()) {
      LOG_ERR("FileBrowser", "Failed to save Page Overlay mode for PNG sleep image");
    }
  }
  requestUpdate();
}

void FileBrowserActivity::unpinSleepFavorite() {
  if (APP_STATE.favoriteSleepImagePath.empty()) {
    return;
  }

  APP_STATE.favoriteSleepImagePath.clear();
  if (!APP_STATE.saveToFile()) {
    LOG_ERR("FileBrowser", "Failed to clear favorite sleep image path");
    return;
  }
  LOG_INF("FileBrowser", "Cleared favorite sleep image");
  requestUpdate();
}

bool FileBrowserActivity::isPinnedSleepFavorite(const std::string& fullPath) const {
  return APP_STATE.favoriteSleepImagePath == fullPath;
}

void FileBrowserActivity::setPreferredSleepFolder(const std::string& fullPath) {
  const std::string normalizedPath = normalizeDirectoryPath(fullPath);
  const std::string nextPath = isSleepFolderPreferencePath(normalizedPath) ? normalizedPath : std::string();
  if (APP_STATE.preferredSleepFolderPath == nextPath) {
    requestUpdate();
    return;
  }

  APP_STATE.preferredSleepFolderPath = nextPath;
  APP_STATE.clearRecentSleepHistory();
  ImageFolderIndex::invalidate();
  if (!APP_STATE.saveToFile()) {
    LOG_ERR("FileBrowser", "Failed to save preferred sleep folder path: %s", normalizedPath.c_str());
    return;
  }
  LOG_INF("FileBrowser", "Preferred sleep folder set to: %s", nextPath.empty() ? "<default>" : nextPath.c_str());
  requestUpdate();
}

void FileBrowserActivity::clearPreferredSleepFolder() {
  if (APP_STATE.preferredSleepFolderPath.empty()) {
    requestUpdate();
    return;
  }

  APP_STATE.preferredSleepFolderPath.clear();
  APP_STATE.clearRecentSleepHistory();
  ImageFolderIndex::invalidate();
  if (!APP_STATE.saveToFile()) {
    LOG_ERR("FileBrowser", "Failed to clear preferred sleep folder path");
    return;
  }
  LOG_INF("FileBrowser", "Cleared preferred sleep folder");
  requestUpdate();
}

bool FileBrowserActivity::isPreferredSleepFolder(const std::string& fullPath) const {
  return APP_STATE.preferredSleepFolderPath == normalizeDirectoryPath(fullPath);
}

void FileBrowserActivity::pinBootFavorite(const std::string& fullPath) {
  APP_STATE.favoriteBootImagePath = fullPath;
  if (!APP_STATE.saveToFile()) {
    LOG_ERR("FileBrowser", "Failed to save favorite boot image path: %s", fullPath.c_str());
    return;
  }
  LOG_INF("FileBrowser", "Pinned favorite boot image: %s", fullPath.c_str());
  requestUpdate();
}

void FileBrowserActivity::unpinBootFavorite() {
  if (APP_STATE.favoriteBootImagePath.empty()) {
    return;
  }

  APP_STATE.favoriteBootImagePath.clear();
  if (!APP_STATE.saveToFile()) {
    LOG_ERR("FileBrowser", "Failed to clear favorite boot image path");
    return;
  }
  LOG_INF("FileBrowser", "Cleared favorite boot image");
  requestUpdate();
}

bool FileBrowserActivity::isPinnedBootFavorite(const std::string& fullPath) const {
  return APP_STATE.favoriteBootImagePath == fullPath;
}

void FileBrowserActivity::showFileActionMenu(const std::string& entry, bool ignoreInitialConfirmRelease) {
  const std::string fullPath = buildFullPath(basepath, entry);
  std::vector<FileBrowserActionActivity::MenuItem> items = BookActions::buildBookActionItems(fullPath, false);
  items.insert(items.begin(), {FileBrowserAction::Rename, StrId::STR_RENAME});

  if (BookActions::canSendNearby(fullPath)) {
    items.push_back({FileBrowserAction::SendNearby, StrId::STR_SEND_NEARBY_BOOK});
  }

  const bool canPinFavorite = isSleepImageFile(entry);
  if (canPinFavorite) {
    items.push_back(
        {isPinnedSleepFavorite(fullPath) ? FileBrowserAction::UnpinFavorite : FileBrowserAction::PinFavorite,
         isPinnedSleepFavorite(fullPath) ? StrId::STR_UNPIN_AS_FAVORITE : StrId::STR_PIN_AS_FAVORITE});
  }

  const bool canPinBootFavorite = isBootImageFile(entry);
  if (canPinBootFavorite) {
    items.push_back(
        {isPinnedBootFavorite(fullPath) ? FileBrowserAction::UnpinBootFavorite : FileBrowserAction::PinBootFavorite,
         isPinnedBootFavorite(fullPath) ? StrId::STR_CLEAR_BOOT_SCREEN : StrId::STR_SET_AS_BOOT_SCREEN});
  }
  if (entrySelectable(entry)) items.push_back({FileBrowserAction::SelectItems, StrId::STR_FILES_SELECT});

  startActivityForResult(
      std::make_unique<FileBrowserActionActivity>(renderer, mappedInput, getFileName(entry), std::move(items),
                                                  ignoreInitialConfirmRelease),
      [this, fullPath, entry](const ActivityResult& result) {
        longPressConfirmHandled = false;
        if (result.isCancelled) {
          return;
        }

        const auto action = static_cast<FileBrowserAction>(std::get<FileBrowserActionResult>(result.data).action);
        switch (action) {
          case FileBrowserAction::SyncProgress:
            BookActions::syncProgress(renderer, mappedInput, fullPath, syncReturnResume());
            requestUpdate();
            return;
          case FileBrowserAction::ToggleBookStatsTracking: {
            bool enabled = false;
            {
              RenderLock lock(*this);
              if (!BookActions::toggleBookStatsTracking(fullPath, enabled)) {
                const std::string error = std::string(tr(STR_TRACK_READING_STATS)) + " " + tr(STR_FAILED_LOWER);
                BookActions::drawToast(renderer, error.c_str());
              } else {
                BookActions::drawToast(renderer, tr(STR_TRACK_READING_STATS),
                                       enabled ? tr(STR_ENABLED) : tr(STR_DISABLED));
              }
            }
            delay(1000);
            requestUpdate();
            return;
          }
          case FileBrowserAction::ReadingStats:
            if (auto statsActivity =
                    BookActions::createReadingStatsActivity(renderer, mappedInput, fullPath, getFileName(entry))) {
              startActivityForResult(std::move(statsActivity), [this](const ActivityResult&) {
                markFinishedRowsStale();
                requestUpdate();
              });
            } else {
              LOG_ERR("FileBrowser", "Failed to open reading stats for: %s", fullPath.c_str());
            }
            return;
          case FileBrowserAction::Rename:
            startRenameFile(fullPath, entry);
            return;
          case FileBrowserAction::SendNearby:
            activityManager.goToNearbyBookSend(fullPath, false);
            return;
          case FileBrowserAction::Delete:
            promptDeleteFile(fullPath, entry);
            return;
          case FileBrowserAction::DeleteCache:
            startActivityForResult(std::make_unique<ConfirmationActivity>(
                                       renderer, mappedInput, BookActions::confirmationHeading(StrId::STR_DELETE_CACHE),
                                       getFileName(entry)),
                                   [this, fullPath](const ActivityResult& confirmation) {
                                     if (!confirmation.isCancelled) {
                                       if (!BookActions::clearBookCache(fullPath)) {
                                         LOG_ERR("FileBrowser", "Failed to clear book cache for: %s", fullPath.c_str());
                                       } else {
                                         BookActions::drawToast(renderer, tr(STR_BOOK_CACHE_DELETED));
                                         delay(1000);
                                       }
                                     }
                                     markFinishedRowsStale();
                                     requestUpdate();
                                   });
            return;
          case FileBrowserAction::DeleteStats:
            startActivityForResult(
                std::make_unique<ConfirmationActivity>(renderer, mappedInput,
                                                       BookActions::confirmationHeading(StrId::STR_DELETE_BOOK_STATS),
                                                       getFileName(entry)),
                [this, fullPath](const ActivityResult& confirmation) {
                  if (!confirmation.isCancelled) {
                    if (!BookActions::deleteBookStats(fullPath)) {
                      LOG_ERR("FileBrowser", "Failed to delete book stats for: %s", fullPath.c_str());
                    } else {
                      BookActions::drawToast(renderer, tr(STR_BOOK_STATS_DELETED));
                      delay(1000);
                    }
                  }
                  markFinishedRowsStale();
                  requestUpdate();
                });
            return;
          case FileBrowserAction::ResetReaderSettings:
            startActivityForResult(
                std::make_unique<ConfirmationActivity>(
                    renderer, mappedInput, BookActions::confirmationHeading(StrId::STR_RESET_BOOK_READER_SETTINGS),
                    getFileName(entry)),
                [this, fullPath](const ActivityResult& confirmation) {
                  if (!confirmation.isCancelled) {
                    if (!BookActions::resetBookReaderSettings(fullPath)) {
                      LOG_ERR("FileBrowser", "Failed to reset reader settings for: %s", fullPath.c_str());
                    } else {
                      BookActions::drawToast(renderer, tr(STR_BOOK_READER_SETTINGS_RESET));
                      delay(1000);
                    }
                  }
                  requestUpdate();
                });
            return;
          case FileBrowserAction::ResetReading:
            startActivityForResult(std::make_unique<ConfirmationActivity>(
                                       renderer, mappedInput,
                                       BookActions::confirmationHeading(StrId::STR_RESET_READING), getFileName(entry)),
                                   [this, fullPath, name = getFileName(entry)](const ActivityResult& confirmation) {
                                     if (!confirmation.isCancelled) {
                                       if (!BookActions::resetReading(fullPath, name)) {
                                         LOG_ERR("FileBrowser", "Failed to reset reading for: %s", fullPath.c_str());
                                       } else {
                                         BookActions::drawToast(renderer, tr(STR_READING_RESET_DONE));
                                         delay(1000);
                                       }
                                     }
                                     markFinishedRowsStale();
                                     requestUpdate();
                                   });
            return;
          case FileBrowserAction::ToggleCompleted:
            if (BookActions::toggleBookCompleted(fullPath, getFileName(entry), completedFeedbackIsFinished)) {
              pendingCompletedFeedback = true;
              completedFeedbackShowTime = millis();
            }
            markFinishedRowsStale();
            {
              RenderLock lock(*this);
              loadFilesLocked();
              selectorIndex = entryCount() == 0 ? 0 : std::min(selectorIndex, entryCount() - 1);
            }
            requestUpdate(true);
            return;
          case FileBrowserAction::EpubRenderMode: {
            const uint8_t currentIndex =
                BookActions::epubRenderModeDisplayIndex(EpubReaderActivity::loadBookRenderMode(fullPath));
            startActivityForResult(
                std::make_unique<OptionSelectionActivity>(renderer, mappedInput, "EpubRenderModeSelect",
                                                          StrId::STR_EPUB_RENDER_MODE,
                                                          BookActions::epubRenderModeOptions(), currentIndex),
                [this, fullPath](const ActivityResult& selectionResult) {
                  if (!selectionResult.isCancelled) {
                    const auto* selection = std::get_if<OptionSelectionResult>(&selectionResult.data);
                    if (selection != nullptr &&
                        !EpubReaderActivity::saveBookRenderMode(
                            fullPath, BookActions::epubRenderModeForDisplayIndex(selection->index))) {
                      LOG_ERR("FileBrowser", "Failed to save render mode for: %s", fullPath.c_str());
                    }
                  }
                  requestUpdate();
                });
            return;
          }
          case FileBrowserAction::PinFavorite:
            if (FsHelpers::hasPngExtension(fullPath)) {
              startActivityForResult(
                  std::make_unique<ConfirmationActivity>(renderer, mappedInput, "", tr(STR_PIN_PNG_WARNING)),
                  [this, fullPath](const ActivityResult& confirmation) {
                    if (!confirmation.isCancelled) {
                      pinSleepFavorite(fullPath);
                    }
                  });
            } else {
              pinSleepFavorite(fullPath);
            }
            return;
          case FileBrowserAction::UnpinFavorite:
            unpinSleepFavorite();
            return;
          case FileBrowserAction::PinBootFavorite:
            pinBootFavorite(fullPath);
            return;
          case FileBrowserAction::UnpinBootFavorite:
            unpinBootFavorite();
            return;
          case FileBrowserAction::UploadFolderProgress:
          case FileBrowserAction::SetSleepFolder:
          case FileBrowserAction::ClearSleepFolder:
          case FileBrowserAction::RemoveFromRecents:
          case FileBrowserAction::ViewBookmarks:
          case FileBrowserAction::ViewClippings:
          case FileBrowserAction::DeleteBookmarks:
          case FileBrowserAction::DeleteClippings:
            return;
          case FileBrowserAction::SelectItems:
            enterSelection(entry);
            return;
          default:
            return;
        }
      });
}

void FileBrowserActivity::startRenameFile(const std::string& fullPath, const std::string& entry) {
  const std::string extension = getFileExtension(entry);
  if (entry.size() <= extension.size() || extension.size() + 1 >= NAME_BUFFER_SIZE) {
    LOG_ERR("FileBrowser", "Invalid rename source: %s", entry.c_str());
    return;
  }

  const std::string initialStem = utf8ComposeNfc(entry.substr(0, entry.size() - extension.size()));
  const size_t maxStemLength = NAME_BUFFER_SIZE - extension.size() - 1;
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_RENAME), initialStem,
                                                           maxStemLength, InputType::Text, 1);
  if (!keyboard) {
    LOG_ERR("FileBrowser", "OOM: rename keyboard");
    return;
  }

  startActivityForResult(std::move(keyboard), [this, fullPath, entry, extension](const ActivityResult& result) {
    if (result.isCancelled) return;
    const auto* keyboardResult = std::get_if<KeyboardResult>(&result.data);
    if (!keyboardResult) {
      LOG_ERR("FileBrowser", "Rename returned an unexpected result");
      return;
    }
    renameFile(fullPath, entry, keyboardResult->text, extension);
  });
}

void FileBrowserActivity::renameFile(const std::string& oldPath, const std::string& oldEntry,
                                     const std::string& newStem, const std::string& extension) {
  const std::string newEntry = newStem + extension;
  if (newEntry.size() >= NAME_BUFFER_SIZE || !FsHelpers::isSafePathComponent(newEntry)) {
    LOG_ERR("FileBrowser", "Invalid rename target: %s", newEntry.c_str());
    return;
  }
  if (newEntry == utf8ComposeNfc(oldEntry)) return;

  const std::string parentPath = FsHelpers::extractFolderPath(oldPath);
  const std::string newPath = (parentPath == "/" ? parentPath : parentPath + "/") + newEntry;
  if (Storage.exists(newPath.c_str())) {
    LOG_ERR("FileBrowser", "Rename target already exists: %s", newPath.c_str());
    return;
  }

  const auto migration = BookMoveUtils::renameFilePreservingBookState(oldPath, newPath);
  if (migration != BookMoveUtils::RenameMigrationResult::Success &&
      migration != BookMoveUtils::RenameMigrationResult::KeepRenamed) {
    LOG_ERR("FileBrowser", "Could not rename file while preserving reader state: %s -> %s", oldPath.c_str(),
            newPath.c_str());
    return;
  }
  if (migration == BookMoveUtils::RenameMigrationResult::KeepRenamed) {
    LOG_ERR("FileBrowser", "Rename kept new path after incomplete state rollback: %s", newPath.c_str());
  }

  library::invalidateLibraryIndex();
  ImageFolderIndex::invalidateForPath(oldPath.c_str());
  ImageFolderIndex::invalidateForPath(newPath.c_str());
  sdFontSystem.markRegistryDirtyForPath(oldPath.c_str());
  sdFontSystem.markRegistryDirtyForPath(newPath.c_str());
  dictionaryRegistry.markDirty();
  {
    RenderLock lock(*this);
    loadFilesLocked();
    selectorIndex = findEntry(newEntry);
    if (entryCount() > 0 && selectorIndex >= entryCount()) selectorIndex = entryCount() - 1;
    topIndex = followListSelection(static_cast<int>(selectorIndex), 0, visibleRows, static_cast<int>(entryCount()));
    listNav.reset(static_cast<int>(selectorIndex));
    listNav.top = topIndex;
    listNav.visibleRows = visibleRows;
  }
  requestUpdate(true);
}

void FileBrowserActivity::toggleHiddenFiles() {
  const std::string currentEntry =
      (entryCount() > 0 && selectorIndex < entryCount()) ? entryNameAt(selectorIndex) : std::string();
  SETTINGS.showHiddenFiles = SETTINGS.showHiddenFiles ? 0 : 1;
  if (!SETTINGS.saveToFile()) {
    LOG_ERR("FileBrowser", "Failed to save showHiddenFiles=%u", SETTINGS.showHiddenFiles);
  }

  {
    RenderLock lock(*this);
    if (!SETTINGS.showHiddenFiles && containsHiddenPathSegment(basepath)) {
      basepath = "/";
    }

    loadFilesLocked();
    selectorIndex = currentEntry.empty() ? 0 : findEntry(currentEntry);
    if (entryCount() > 0 && selectorIndex >= entryCount()) {
      selectorIndex = entryCount() - 1;
    }
  }
  requestUpdate();
}

void FileBrowserActivity::onDeleteEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<FileBrowserActivity*>(user);
  RenderLock lock(*self);
  if (self->mode != Mode::Books || event.value < 0 || event.value != self->swipeDelete.index) return;
  const size_t row = self->actionWindowFirst + static_cast<size_t>(event.value);
  if (row >= self->entryCount()) return;
  const std::string entry = self->entryNameAt(row);
  self->swipeDelete.close();
  self->app.clearTapFlash();
  if (entry.empty() || entry == "../" || entry == "..") return;
  self->selectorIndex = row;
  const std::string path = buildFullPath(self->basepath, entry);
  lock.unlock();
  if (entry.back() == '/')
    self->promptDeleteDirectory(path, entry);
  else
    self->promptDeleteFile(path, entry);
}

void FileBrowserActivity::onRowEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<FileBrowserActivity*>(user);
  std::string entry;
  {
    RenderLock lock(*self);
    if (event.value < 0) return;
    const size_t row = self->actionWindowFirst + static_cast<size_t>(event.value);
    if (row >= self->entryCount()) return;
    self->selectorIndex = row;
    self->buttonFocus = false;
    entry = self->entryNameAt(self->selectorIndex);
  }
  if (self->selecting) {
    // While selecting, a tap (or a long press) ticks the row; folders do not open.
    self->app.clearTapFlash();
    self->toggleEntrySelection(self->selectorIndex);
    return;
  }
  if (event.longPress && self->mode == Mode::Books) {
    self->showFileSelection = true;
    self->app.clearTapFlash();
    if (entry.back() == '/') {
      self->showDirectoryActionMenu(entry);
    } else {
      self->showFileActionMenu(entry);
    }
    return;
  }
  // Activation navigates or opens; a lingering flash would gray an unrelated
  // row on the next list.
  self->app.clearTapFlash();
  self->activateSelected();
}

void FileBrowserActivity::onSettingsEvent(const fui::ActionEvent&, void* user) {
  auto* self = static_cast<FileBrowserActivity*>(user);
  if (self->mode != Mode::Books || !self->mappedInput.hasTouchHardware()) return;
  self->app.clearTapFlash();
  self->openSettings();
}

void FileBrowserActivity::onSelectDirectoryEvent(const fui::ActionEvent&, void* user) {
  auto* self = static_cast<FileBrowserActivity*>(user);
  self->app.clearTapFlash();
  self->selectDirectory();
}

bool FileBrowserActivity::showsNavBar() const {
  return mode == Mode::Books && !selecting && OrbitInkUi::chromeApplies() && SETTINGS.isLibraryFileBrowserSwapped();
}

void FileBrowserActivity::onNavEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<FileBrowserActivity*>(user);
  if (!self->showsNavBar()) return;
  self->app.clearTapFlash();
  switch (static_cast<OrbitNavBar::Destination>(event.value)) {
    case OrbitNavBar::Destination::Home:
      self->onGoHome();
      break;
    case OrbitNavBar::Destination::Library:
      // This screen is the Files tab: a tap returns to the card's root.
      if (self->basepath != "/") {
        {
          RenderLock lock(*self);
          self->basepath = "/";
          self->loadFilesLocked();
          self->selectorIndex = 0;
          self->topIndex = 0;
          self->showFileSelection = true;
        }
        self->requestUpdate();
      }
      break;
    case OrbitNavBar::Destination::Catalog:
      activityManager.goToBookOrbitHub();
      break;
    case OrbitNavBar::Destination::Settings:
      activityManager.goToSettings();
      break;
    default:
      break;
  }
}

void FileBrowserActivity::selectDirectory() {
  if (mode != Mode::PickDirectory) return;
  ActivityResult result{FilePathResult{normalizeDirectoryPath(basepath)}};
  result.isCancelled = false;
  setResult(std::move(result));
  finish();
}

void FileBrowserActivity::openSettings() {
  const std::string selectedEntry =
      entryCount() > 0 && selectorIndex < entryCount() ? entryNameAt(selectorIndex) : std::string();
  startActivityForResult(
      std::make_unique<SettingsActivity>(renderer, mappedInput, false, true, SettingsActivity::View::FileBrowser),
      [this, selectedEntry](const ActivityResult&) {
        {
          RenderLock lock(*this);
          if (!SETTINGS.showHiddenFiles && containsHiddenPathSegment(basepath)) {
            basepath = "/";
          }
          loadFilesLocked();
          selectorIndex = selectedEntry.empty() ? 0 : findEntry(selectedEntry);
          if (entryCount() > 0 && selectorIndex >= entryCount()) {
            selectorIndex = entryCount() - 1;
          }
          topIndex =
              followListSelection(static_cast<int>(selectorIndex), 0, visibleRows, static_cast<int>(entryCount()));
          listNav.reset(static_cast<int>(selectorIndex));
          listNav.top = topIndex;
          listNav.visibleRows = visibleRows;
        }
        requestUpdate();
      });
}

void FileBrowserActivity::activateSelected() {
  if (lockNextConfirmRelease) {
    lockNextConfirmRelease = false;
    return;
  }
  if (entryCount() == 0) return;

  const std::string entry = entryNameAt(selectorIndex);
  const bool isDirectory = (entry.back() == '/');

  // Firmware picker: select file -> return path; navigate into directories normally.
  if (mode == Mode::PickFirmware && !isDirectory) {
    std::string cleanBasePath = basepath;
    if (cleanBasePath.back() != '/') cleanBasePath += "/";
    ActivityResult res{FilePathResult{cleanBasePath + entry}};
    res.isCancelled = false;
    setResult(std::move(res));
    finish();
    return;
  }

  std::string fullPath;
  {
    // listScreen() reads basepath and file entry storage on the render task.
    // Keep their mutation together so it never sees freed row strings.
    RenderLock lock(*this);
    if (basepath.back() != '/') basepath += "/";
    if (isDirectory) {
      basepath += entry.substr(0, entry.length() - 1);
      loadFilesLocked();
      selectorIndex = 0;
      topIndex = 0;
      showFileSelection = true;
    } else {
      fullPath = basepath + entry;
    }
  }
  if (isDirectory) {
    requestUpdate();
  } else {
    onSelectBook(fullPath);
  }
}

void FileBrowserActivity::loop() {
  // Edge Back takes priority over the row-delete handler, which consumes horizontal swipes.
  // The Files tab's root heading has no back arrow (a main destination); Back and the edge
  // swipe still return Home.
  const bool tabRoot = showsNavBar() && basepath == "/";
  if (mappedInput.wasLeftEdgeGesture() || (!tabRoot && TouchHeaderBackButton::wasTapped(mappedInput, renderer))) {
    {
      RenderLock lock(*this);
      // The parent reuses this app; release the row touched before the swipe.
      fui::InputSnapshot cancel{};
      cancel.touchReleased = true;
      cancel.touchX = cancel.touchY = -1;
      // not queued: a synthetic release that ends the touched row's contact, not a tap.
      app.route(cancel);
      app.clearTapFlash();
    }
    navigateBack();
    return;
  }
  if (pendingCompletedFeedback) {
    const bool timedOut = (millis() - completedFeedbackShowTime) >= COMPLETED_FEEDBACK_MS;
    const bool navPressed = mappedInput.wasReleased(MappedInputManager::Button::Left) ||
                            mappedInput.wasReleased(MappedInputManager::Button::Right) ||
                            mappedInput.wasReleased(MappedInputManager::Button::Up) ||
                            mappedInput.wasReleased(MappedInputManager::Button::Down);
    if (timedOut || navPressed) {
      pendingCompletedFeedback = false;
      requestUpdate();
      return;
    }
  }

  // In directory-picker mode the fourth front button selects the folder shown
  // in the path band; Confirm continues to descend into the highlighted child.
  if (mode == Mode::PickDirectory && mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    selectDirectory();
    return;
  }

  // Long press BACK (1s+) toggles hidden files (Books mode only).
  // In firmware-pick mode we keep navigation simple: short Back = up dir / cancel.
  if (mode == Mode::Books && !selecting && !longPressBackHandled &&
      mappedInput.isPressed(MappedInputManager::Button::Back) && mappedInput.getHeldTime() >= GO_HOME_MS &&
      !lockLongPressBack) {
    longPressBackHandled = true;
    toggleHiddenFiles();
    return;
  }

  if (lockLongPressBack && mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    lockLongPressBack = false;
    return;
  }

  const int listSize = static_cast<int>(entryCount());
  if (entryCount() > 0) {
    const std::string entry = entryNameAt(selectorIndex);
    const bool isDirectory = (entry.back() == '/');
    if (mode == Mode::Books && !longPressConfirmHandled && mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
        mappedInput.getHeldTime() >= GO_HOME_MS) {
      longPressConfirmHandled = true;
      if (selecting) {
        showSelectionMenu(true);
      } else if (isDirectory) {
        showDirectoryActionMenu(entry, true);
      } else {
        showFileActionMenu(entry, true);
      }
      return;
    }
  }

  // Touch goes through the FreeInkApp: render() registered the row hit rects;
  // route the snapshot and let onRowEvent dispatch.
  {
    RenderLock lock(*this);
    MappedInputManager::SwipeDir direction = MappedInputManager::SwipeDir::None;
    int sx = 0, sy = 0, ex = 0, ey = 0;
    if (uiReady && mode == Mode::Books && !selecting && mappedInput.wasSwipeWithPoints(direction, sx, sy, ex, ey)) {
      const bool hadReveal = swipeDelete.index >= 0;
      const bool horizontal = swipeDelete.swipe(app, direction, sx, sy, ACTION_ROW);
      if (horizontal || hadReveal) requestUpdate();
      if (horizontal) return;
    }
  }
  fui::InputSnapshot snap{};
  if (redrawTouches.next(uiReady, touchSnapshotFrom(mappedInput), snap, RedrawTouchQueue::anyTarget(app))) {
    if (snap.touchPressed || snap.touchReleased) {
      {
        RenderLock lock(*this);
        if (swipeDelete.dismissTap(app, snap, ACTION_DELETE)) {
          requestUpdate();
          return;
        }
      }
      const auto event = app.route(snap);
      // No pressed-state repaint: the render it triggers would drop a slow
      // tap's release inside the uiReady window (tap-to-activate needed two
      // taps), and it costs a second e-ink refresh per tap.
      if (app.invalidated()) requestUpdate();
      if (event) return;  // dispatched to onRowEvent
    }
  }

  const auto moveSelection = [this, listSize](const int index) {
    {
      RenderLock lock(*this);
      swipeDelete.close();
      selectorIndex = static_cast<size_t>(index);
      showFileSelection = true;
      buttonFocus = true;
      if (static_cast<size_t>(listSize) > MAX_VIRTUAL_LIST_ENTRIES) {
        topIndex = followListSelection(index, topIndex, visibleRows, listSize);
      } else {
        listNav.selected = index;
        listNav.top = topIndex;
        listNav.visibleRows = visibleRows;
        listNav.follow(listSize);
        topIndex = listNav.top;
      }
    }
    requestUpdate();
  };

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (longPressConfirmHandled) {
      longPressConfirmHandled = false;
    } else if (mappedInput.hasTouchHardware() && !buttonFocus && entryCount() > 0) {
      // The focused row is hidden on a touch screen: the first press shows it, the next acts.
      // It also scrolls the row into view, or the next press would act on a row the reader
      // cannot see (the list opened by touch keeps its own scroll position).
      moveSelection(static_cast<int>(selectorIndex));
    } else if (selecting) {
      toggleEntrySelection(selectorIndex);
    } else {
      showFileSelection = true;
      activateSelected();
    }
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    if (longPressBackHandled) {
      longPressBackHandled = false;
      return;
    }
    if (mappedInput.getHeldTime() < GO_HOME_MS) {
      navigateBack();
    }
  }

  if (listSize <= 0) return;

  // Swipes scroll the viewport; the selection stays put and button navigation
  // pulls the view back to it.
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
    bool moved = false;
    {
      RenderLock lock(*this);
      const int delta = swipe == MappedInputManager::SwipeDir::Up ? visibleRows : -visibleRows;
      if (static_cast<size_t>(listSize) > MAX_VIRTUAL_LIST_ENTRIES) {
        const int nextTop = scrollListBy(topIndex, delta, visibleRows, listSize);
        moved = nextTop != topIndex;
        topIndex = nextTop;
      } else {
        listNav.selected = static_cast<int>(selectorIndex);
        listNav.top = topIndex;
        listNav.visibleRows = visibleRows;
        // Page by the measured rows, like the button navigation below: with
        // wrapped rows the fixed-height estimate skips entries.
        const int page = listNav.pageRowsFor(listSize);
        moved = listNav.scrollBy(swipe == MappedInputManager::SwipeDir::Up ? page : -page, listSize);
        topIndex = listNav.top;
      }
    }
    if (moved) {
      requestUpdate();
    }
    return;
  }

  const auto moveNext = [this, listSize, &moveSelection] {
    moveSelection(ButtonNavigator::nextIndex(static_cast<int>(selectorIndex), listSize));
  };
  const auto movePrevious = [this, listSize, &moveSelection] {
    moveSelection(ButtonNavigator::previousIndex(static_cast<int>(selectorIndex), listSize));
  };
  const auto pageNext = [this, listSize, &moveSelection] {
    int nextIndex;
    {
      RenderLock lock(*this);
      nextIndex = ButtonNavigator::nextPageIndex(
          static_cast<int>(selectorIndex), listSize,
          static_cast<size_t>(listSize) > MAX_VIRTUAL_LIST_ENTRIES ? visibleRows : listNav.pageRowsFor(listSize));
    }
    moveSelection(nextIndex);
  };
  const auto pagePrevious = [this, listSize, &moveSelection] {
    int previousIndex;
    {
      RenderLock lock(*this);
      previousIndex = ButtonNavigator::previousPageIndex(
          static_cast<int>(selectorIndex), listSize,
          static_cast<size_t>(listSize) > MAX_VIRTUAL_LIST_ENTRIES ? visibleRows : listNav.pageRowsFor(listSize));
    }
    moveSelection(previousIndex);
  };
  if (mode == Mode::PickDirectory) {
    // The front-right button selects this folder. Keep navigation on the side
    // buttons so the remaining front-left button is not a misleading one-way control.
    buttonNavigator.onRelease({MappedInputManager::Button::Down}, moveNext);
    buttonNavigator.onRelease({MappedInputManager::Button::Up}, movePrevious);
    buttonNavigator.onContinuous({MappedInputManager::Button::Down}, pageNext);
    buttonNavigator.onContinuous({MappedInputManager::Button::Up}, pagePrevious);
  } else {
    buttonNavigator.onNextRelease(moveNext);
    buttonNavigator.onPreviousRelease(movePrevious);
    buttonNavigator.onNextContinuous(pageNext);
    buttonNavigator.onPreviousContinuous(pagePrevious);
  }
}

void FileBrowserActivity::navigateBack() {
  if (selecting) {
    leaveSelection();
    return;
  }
  if (basepath != "/") {
    {
      RenderLock lock(*this);
      const std::string oldPath = basepath;
      basepath.replace(basepath.find_last_of('/'), std::string::npos, "");
      if (basepath.empty()) basepath = "/";
      loadFilesLocked();

      const std::string dirName = oldPath.substr(oldPath.find_last_of('/') + 1) + "/";
      selectorIndex = findEntry(dirName);
      showFileSelection = true;
      topIndex = followListSelection(static_cast<int>(selectorIndex), 0, visibleRows, static_cast<int>(entryCount()));
    }
    requestUpdate();
  } else if (mode != Mode::Books) {
    ActivityResult result;
    result.isCancelled = true;
    setResult(std::move(result));
    finish();
  } else {
    onGoHome();
  }
}

namespace {

std::string getFileName(std::string filename) {
  if (filename.back() == '/') {
    filename.pop_back();
    if (!UITheme::getInstance().getTheme().showsFileIcons()) {
      filename = "[" + filename + "]";
    }
  } else {
    const auto pos = filename.rfind('.');
    if (pos != std::string::npos) filename.resize(pos);
  }
  // Compose only the display copy; filesystem lookup needs the raw entry bytes.
  utf8ComposeNfcInPlace(filename.data());
  filename.resize(strlen(filename.c_str()));
  return filename;
}

std::string getFileExtension(const std::string& filename) {
  if (filename.back() == '/') {
    return "";
  }
  const auto pos = filename.rfind('.');
  if (pos == std::string::npos) {
    return "";
  }
  return filename.substr(pos);
}

}  // namespace

void FileBrowserActivity::listScreen(UiApp::ScreenType& screen, void* user) {
  static_cast<FileBrowserActivity*>(user)->buildListScreen(screen);
}

void FileBrowserActivity::buildListScreen(UiApp::ScreenType& screen) {
#ifdef SIMULATOR
  simRowRects.clear();
  selectIconRect = {};
#endif
  const auto& metrics = UITheme::getInstance().getMetrics();
  // Content below the GUI.drawHeader band, above the button hints or the navigation bar.
  const bool navBar = showsNavBar();
  const int bottomReserve =
      navBar ? renderer.getScreenHeight() - OrbitNavBar::top(renderer) : UITheme::getButtonHintsReserve(renderer);
  setUiContentMargin(screen, renderer,
                     fui::Insets{static_cast<int16_t>(TouchHeaderBackButton::contentTop(renderer, mappedInput)), 0,
                                 static_cast<int16_t>(bottomReserve), 0});
  if (navBar) {
    // With Swap Library/Files this screen is the Files tab. Reached from the Menu otherwise,
    // it is a nested screen and keeps only its back arrow.
    OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Library);
    for (int i = 0; i < static_cast<int>(OrbitNavBar::Destination::Count); i++) {
      const Rect cell = OrbitNavBar::cell(renderer, i);
      screen.frame().hit(fui::Rect{static_cast<int16_t>(cell.x), static_cast<int16_t>(cell.y),
                                   static_cast<int16_t>(cell.width), static_cast<int16_t>(cell.height)},
                         ACTION_NAV, static_cast<int16_t>(i), fui::InputTouch);
    }
  }

  if (mode == Mode::Books && !selecting && mappedInput.hasTouchHardware()) {
    const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
    const auto backLayout = TouchHeaderBackButton::layout(header);
    // The OrbitInk heading is fixed: the icons share the back action's line, without the
    // legacy header's vertical offset. Its icons come from the OrbitInk set.
    const bool orbitInk = OrbitInkUi::chromeApplies();
    const int offset = orbitInk ? 0 : TouchHeaderBackButton::TITLE_VERTICAL_OFFSET;
    const auto headerIcon = [&](const int slot, const fui::ActionId action, const int16_t value,
                                const fui::BitmapRef& icon) {
      const fui::Rect rect{static_cast<int16_t>(header.x + header.width - backLayout.iconRect.width * (slot + 1)),
                           static_cast<int16_t>(backLayout.iconRect.y), static_cast<int16_t>(backLayout.iconRect.width),
                           static_cast<int16_t>(backLayout.iconRect.height)};
      fui::ButtonProps button;
      button.action = action;
      button.value = value;
      button.styles = fui::plainStyles(fui::Paint::solid(fui::Color::Black));
      button.minTouchSize = screen.theme().minTouchSize;
      screen.button(button, rect);
#ifdef SIMULATOR
      if (action == ACTION_BATCH) selectIconRect = rect;
#endif
      const int16_t iconX = static_cast<int16_t>(rect.x + (rect.width - icon.width) / 2);
      const int16_t iconY =
          static_cast<int16_t>(backLayout.iconRect.y + offset + (backLayout.iconRect.height - icon.height) / 2);
      screen.target().bitmap(fui::Rect{iconX, iconY, icon.width, icon.height}, icon, fui::BitmapMode::Center,
                             fui::Paint::solid(fui::Color::Black));
    };
    headerIcon(
        0, ACTION_SETTINGS, 0,
        orbitInk ? fui::bitmapFromIcon(ORBITINK_ICON(controls)) : fui::bitmapFromIcon(icon_sliders_horizontal_24));
    if (folderAllowsSelection()) {
      headerIcon(1, ACTION_BATCH, BATCH_START,
                 orbitInk ? fui::bitmapFromIcon(ORBITINK_ICON(check)) : fui::bitmapFromIcon(icon_book_check_24));
    }
  }
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  if (mode == Mode::PickDirectory && mappedInput.hasTouchHardware()) {
    const auto& theme = screen.theme();
    const int16_t height = std::max(theme.rowHeight, theme.minTouchSize);
    const auto actions = screen.takeBottom(static_cast<int16_t>(height + metrics.verticalSpacing));
    fui::ButtonProps select;
    select.label = I18n::getInstance().get(pickerConfirm);
    select.action = ACTION_SELECT_DIRECTORY;
    select.inputMask = fui::InputTouch;
    select.styles = fui::outlinedButtonStyles();
    select.minTouchSize = theme.minTouchSize;
    const fui::Rect button{static_cast<int16_t>(actions.x + metrics.contentSidePadding), actions.y,
                           static_cast<int16_t>(actions.width - metrics.contentSidePadding * 2), height};
#ifdef SIMULATOR
    directorySelectRect = button;
#endif
    screen.button(select, button);
  }

  if (selecting && mappedInput.hasTouchHardware()) {
    // All / Move / Delete under the list. Move and Delete wait for a selection; Delete
    // still asks for confirmation.
    const auto& theme = screen.theme();
    const int16_t height = std::max(theme.rowHeight, theme.minTouchSize);
    const auto actions = screen.takeBottom(static_cast<int16_t>(height + metrics.verticalSpacing));
    const int16_t gap = static_cast<int16_t>(metrics.contentSidePadding / 2);
    const int16_t inner = static_cast<int16_t>(actions.width - metrics.contentSidePadding * 2);
    const int16_t width = static_cast<int16_t>((inner - gap * 2) / 3);
    const bool any = !selectedEntries.empty();
    const char* labels[] = {allSelected() ? tr(STR_FILES_SELECT_NONE) : tr(STR_FILES_SELECT_ALL), tr(STR_FILES_MOVE),
                            tr(STR_DELETE)};
    const int16_t values[] = {BATCH_ALL, BATCH_MOVE, BATCH_DELETE};
    for (int i = 0; i < 3; ++i) {
      fui::ButtonProps button;
      button.label = labels[i];
      button.action = ACTION_BATCH;
      button.value = values[i];
      button.inputMask = fui::InputTouch;
      button.styles = fui::outlinedButtonStyles();
      button.minTouchSize = theme.minTouchSize;
      button.enabled = i == 0 || any;
      const fui::Rect rect{static_cast<int16_t>(actions.x + metrics.contentSidePadding + i * (width + gap)), actions.y,
                           width, height};
#ifdef SIMULATOR
      batchRects[i] = rect;
#endif
      screen.button(button, rect);
    }
  }

  // Full path band above any touch actions: separator on top, left-truncated so the
  // deepest directory stays visible.
  {
    const int pathLineHeight = renderer.getLineHeight(SMALL_FONT_ID);
    // In a protected folder a line above the path says why there is no Select icon.
    const bool protectedNote = mode == Mode::Books && !folderAllowsSelection();
    const int noteHeight = protectedNote ? pathLineHeight : 0;
    const fui::Rect band =
        screen.takeBottom(static_cast<int16_t>(noteHeight + pathLineHeight + metrics.verticalSpacing));
    screen.target().fill(fui::Rect{band.x, band.y, band.width, 3}, fui::Paint::solid(fui::Color::Black));
    const int pathMaxWidth = band.width - metrics.contentSidePadding * 2;
    const int firstLineY = band.y + metrics.verticalSpacing / 2 +
                           (band.height - metrics.verticalSpacing / 2 - pathLineHeight - noteHeight) / 2;
    if (protectedNote) {
      const std::string note = renderer.truncatedText(SMALL_FONT_ID, tr(STR_FILES_PROTECTED_FOLDER), pathMaxWidth);
      renderer.drawText(SMALL_FONT_ID, band.x + metrics.contentSidePadding, firstLineY, note.c_str());
    }
    const int pathY = firstLineY + noteHeight;
    const char* pathStr = basepath.c_str();
    const char* pathDisplay = pathStr;
    char leftTruncBuf[256];
    if (renderer.getTextWidth(renderer.filenameFontId(SMALL_FONT_ID), pathStr) > pathMaxWidth) {
      const char ellipsis[] = "\xe2\x80\xa6";  // UTF-8 ellipsis (…)
      const int ellipsisWidth = renderer.getTextWidth(renderer.filenameFontId(SMALL_FONT_ID), ellipsis);
      const int available = pathMaxWidth - ellipsisWidth;
      // Walk forward from the start until the suffix fits, skipping UTF-8 continuation bytes
      const char* p = pathStr;
      while (*p) {
        if (renderer.getTextWidth(renderer.filenameFontId(SMALL_FONT_ID), p) <= available) break;
        ++p;
        while (*p && (static_cast<unsigned char>(*p) & 0xC0) == 0x80) ++p;
      }
      snprintf(leftTruncBuf, sizeof(leftTruncBuf), "%s%s", ellipsis, p);
      pathDisplay = leftTruncBuf;
    }
    renderer.drawText(renderer.filenameFontId(SMALL_FONT_ID), band.x + metrics.contentSidePadding, pathY, pathDisplay);
  }

  const size_t totalEntries = entryCount();
  if (totalEntries == 0) {
    const char* emptyMessage =
        fileListMemoryLimited
            ? tr(STR_MEMORY_ERROR)
            : (fileListReadFailed ? tr(STR_ERROR_GENERAL_FAILURE)
                                  : (mode == Mode::PickFirmware ? tr(STR_NO_BIN_FILES) : tr(STR_NO_FILES_FOUND)));
    screen.centeredText(emptyMessage, screen.theme().bodyText);
    return;
  }

  fui::ListProps props;
  if (selecting) {
    // A square check box at the row's end, inked when the row is selected.
    props.toggleCheckbox = true;
    props.toggleWidth = 28;
    props.toggleHeight = 28;
  }
  const bool twoLineRows = usesTwoLineFileBrowserRows();
  const auto rowType = twoLineRows ? UiListRowType::WithSubtitle : UiListRowType::SingleLine;
  props.labelText = screen.theme().bodyText;
  props.labelText.maxLines = twoLineRows ? 2 : 1;
  const fui::Rect listRect = screen.body();
  const auto rows = configureUiList(props, screen.theme(), listRect, rowType);
  visibleRows = rows > 0 ? rows : 1;
  const bool usesVirtualList = totalEntries <= MAX_VIRTUAL_LIST_ENTRIES;
  // Like the Library: a touch screen shows no focused row until a button moves the focus.
  const bool highlight = !mappedInput.hasTouchHardware() || buttonFocus;
  if (usesVirtualList) {
    listNav.selected = highlight ? static_cast<int>(selectorIndex) : -1;
    listNav.top = topIndex;
    listNav.visibleRows = visibleRows;
    listNav.syncToProps(listRect, props.rowHeight, props.rowGap, static_cast<int>(totalEntries), props);
    topIndex = listNav.top;
  } else {
    // FreeInkUI's virtual list carries both its count and selection in 16-bit
    // fields. Keep the proven local-window path for unusually large folders.
    topIndex = scrollListBy(topIndex, 0, visibleRows, static_cast<int>(totalEntries));
  }
  const size_t drawCount = std::min<size_t>(visibleRows, totalEntries - static_cast<size_t>(topIndex));
  actionWindowFirst = usesVirtualList ? 0 : static_cast<size_t>(topIndex);
  if (finishedRowsStale.exchange(false, std::memory_order_acq_rel)) finishedCache.clear();

  // Only materialize the visible window. Large folders continue to use
  // FileIndex instead of duplicating every filename on the heap for UI rows.
  std::vector<std::string> names(drawCount);
  std::vector<std::string> values(drawCount);
  std::vector<fui::ListItem> items;
  items.reserve(drawCount);
  for (size_t i = 0; i < drawCount; i++) {
    const size_t entryIndex = static_cast<size_t>(topIndex) + i;
    const std::string entry = entryNameAt(entryIndex);
    names[i] = getFileName(entry);
    if (SETTINGS.hideFileExtension == 0) values[i] = getFileExtension(entry);
    const std::string fullPath = buildFullPath(basepath, entry);
    if (isPinnedBootFavorite(fullPath)) {
      values[i] = values[i].empty() ? "⏻" : "⏻ " + values[i];
    }
    if ((entry.back() == '/' && isPreferredSleepFolder(fullPath)) || isPinnedSleepFavorite(fullPath)) {
      values[i] = values[i].empty() ? "*" : "* " + values[i];
    }
    fui::ListItem item;
    item.label = names[i].c_str();
    if (!values[i].empty()) item.value = values[i].c_str();
    const UIIcon icon = isFinishedBook(entry, fullPath) ? UIIcon::BookCheck : UITheme::getFileIcon(entry);
    item.icon = listIconFor(icon, twoLineRows ? 32 : 24);
    item.actionValue = static_cast<int16_t>(usesVirtualList ? entryIndex : i);
    if (selecting) {
      item.toggle = true;
      item.toggleChecked = isEntrySelected(entry);
      // Hidden and system entries stay out of any batch.
      item.enabled = entrySelectable(entry);
    }
    items.push_back(item);
  }

  props.items = items.data();
  props.count = static_cast<uint16_t>(usesVirtualList ? totalEntries : items.size());
  props.itemsWindowFirst = usesVirtualList ? static_cast<uint16_t>(topIndex) : 0;
  props.itemsWindowCount = usesVirtualList ? static_cast<uint16_t>(drawCount) : 0;
  if (!usesVirtualList) {
    props.selectedIndex = highlight && selectorIndex >= static_cast<size_t>(topIndex) &&
                                  selectorIndex < static_cast<size_t>(topIndex) + drawCount
                              ? static_cast<int16_t>(selectorIndex - static_cast<size_t>(topIndex))
                              : -1;
    props.topIndex = 0;
    props.nav = nullptr;
  }
  const auto reveal = swipeDelete.reveal(ACTION_DELETE);
  props.reveal = &reveal;
  props.action = ACTION_ROW;
  props.inputMask = mode == Mode::Books ? static_cast<uint16_t>(fui::InputTouch | fui::InputLongPress)
                                        : fui::InputTouch;  // physical buttons stay in loop()
  props.valueInset = 8;                                     // air between the extension and the row edge
  // A file extension is short, so do not sacrifice most of a two-line title
  // to visually balance it with the value column.
  props.balanceWrappedLabelWithValue = false;
  // The pinned FreeInkUI list computes its partial-row preview from
  // `top + visibleRows`, which is not reliable when wrapped rows consume more
  // than one line. Keep every rendered item contiguous until the SDK exposes
  // the consumed index.
  props.partialTrailingRow = false;
  {
    FilenameUiFontScope fonts(uiTarget, renderer);
    screen.list(props);
  }
  if (usesVirtualList) topIndex = listNav.top;
#ifdef SIMULATOR
  // Rows are local to the drawn window (actionWindowFirst) on the large-folder path.
  simRowRects.addList(listRect, static_cast<int>(actionWindowFirst) + (usesVirtualList ? topIndex : 0),
                      usesVirtualList ? listNav.drawnRows : static_cast<int>(drawCount), props.rowHeight,
                      std::max<int>(0, props.rowGap));
#endif
  // The nav path knows how many rows the layout actually fits; the local
  // window path has only the fixed-height estimate.
  const auto indicatorRows =
      static_cast<uint16_t>(usesVirtualList ? listNav.pageRowsFor(static_cast<int>(totalEntries)) : visibleRows);
  fui::drawListScrollIndicator(screen.target(), listRect, totalEntries, indicatorRows, topIndex,
                               screen.theme().listScrollWidth, screen.theme().listScrollSide,
                               screen.theme().listScrollInset);
}

void FileBrowserActivity::render(RenderLock&&) {
  renderer.clearScreen();

  const auto pageWidth = renderer.getScreenWidth();
  const auto& metrics = UITheme::getInstance().getMetrics();

  std::string folderName =
      mode == Mode::PickFirmware
          ? std::string(tr(STR_SELECT_FIRMWARE_FILE))
          : (mode == Mode::PickDirectory
                 ? std::string(I18n::getInstance().get(pickerTitle))
                 : ((basepath == "/") ? std::string(showsNavBar() ? tr(STR_NAV_FILES) : tr(STR_SD_CARD))
                                      : basepath.substr(basepath.rfind('/') + 1)));
  // Header via GUI.drawHeader (already FreeInkUI-themed) for the battery
  // indicator; the rest of the screen renders through the app.
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  if (selecting) {
    char count[48];
    if (selectedEntries.empty()) {
      snprintf(count, sizeof(count), "%s", tr(STR_FILES_NONE_SELECTED));
    } else if (selectedEntries.size() == 1) {
      snprintf(count, sizeof(count), "%s", tr(STR_FILES_ONE_SELECTED));
    } else {
      snprintf(count, sizeof(count), tr(STR_FILES_SELECTED_FORMAT), static_cast<int>(selectedEntries.size()));
    }
    folderName = count;
  }
  const bool filenameTitle = mode == Mode::Books && basepath != "/" && !selecting;
  if (mappedInput.hasTouchHardware()) {
    const auto spec = uiScaleSpec();
    if (filenameTitle) uiTarget.setFont(fui::GfxRendererTarget::FONT_TITLE, renderer.filenameFontId(spec.titleFontId));
    // Select and Settings share the heading's right end outside selection.
    const int rightReserve =
        mode == Mode::Books && !selecting ? TouchHeaderBackButton::layout(header).iconRect.width * 2 + 8 : 0;
    // The Files tab's root is a main destination: no back arrow, like the Library tab.
    const bool showBack = !(showsNavBar() && basepath == "/");
    TouchHeaderBackButton::draw(renderer, uiTarget, header, folderName.c_str(), false, rightReserve, nullptr,
                                TouchHeaderBackButton::TITLE_VERTICAL_OFFSET, true, showBack);
    uiTarget.setFont(fui::GfxRendererTarget::FONT_TITLE, spec.titleFontId);
  } else {
    GUI.drawHeader(renderer, header, folderName.c_str(), nullptr, false, true, filenameTitle);
  }

  uiReady = false;
  for (int pass = 0; pass < 8; ++pass) {
    renderUiApp(app, uiTarget);
    if (!listNav.consumeRebuildNeeded()) break;
  }
  uiReady = true;

  const size_t visibleEntries = entryCount();
  const auto backLabel = (basepath == "/") ? (mode == Mode::Books ? mappedInput.withBackArrow(tr(STR_HOME))
                                                                  : mappedInput.withBackArrow(tr(STR_BACK)))
                                           : mappedInput.withBackArrow(tr(STR_BACK));
  // In PickFirmware mode, Confirm on a .bin returns the path to the caller (not "open"); show
  // STR_SELECT instead. Directories in the same picker still descend, so keep STR_OPEN there.
  const bool selectingFirmwareFile =
      mode == Mode::PickFirmware && visibleEntries > 0 && std::string(entryNameAt(selectorIndex)).back() != '/';
  const char* confirmLabel =
      visibleEntries == 0
          ? ""
          : (selecting ? tr(STR_FILES_SELECT) : (selectingFirmwareFile ? tr(STR_SELECT) : tr(STR_OPEN)));
  const auto labels = mappedInput.mapLabels(
      selecting ? mappedInput.withBackArrow(tr(STR_CANCEL)) : backLabel, confirmLabel,
      visibleEntries == 0 || mode == Mode::PickDirectory ? "" : tr(STR_DIR_UP),
      mode == Mode::PickDirectory ? tr(STR_SELECT) : (visibleEntries == 0 ? "" : tr(STR_DIR_DOWN)));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  if (!mappedInput.hasTouch() && mode == Mode::Books && basepath == "/") {
    const int pathLineHeight = renderer.getLineHeight(SMALL_FONT_ID);
    const int bandY = renderer.getScreenHeight() - UITheme::getButtonHintsReserve(renderer) - pathLineHeight -
                      metrics.verticalSpacing;
    const int pathY = bandY + metrics.verticalSpacing / 2 +
                      (pathLineHeight + metrics.verticalSpacing - metrics.verticalSpacing / 2 - pathLineHeight) / 2;
    const int pathMaxWidth = pageWidth - metrics.contentSidePadding * 2;
    const int usedPathWidth = renderer.getTextWidth(SMALL_FONT_ID, basepath.c_str());
    const int hintMaxWidth = pathMaxWidth - usedPathWidth - ROOT_HINT_GAP;
    const auto hint = renderer.truncatedText(SMALL_FONT_ID, tr(STR_TOGGLE_HIDDEN_FILES_HINT), hintMaxWidth);
    const int hintWidth = renderer.getTextWidth(SMALL_FONT_ID, hint.c_str());
    renderer.drawText(SMALL_FONT_ID, pageWidth - metrics.contentSidePadding - hintWidth, pathY, hint.c_str());
  }

  if (pendingCompletedFeedback) {
    GUI.drawPopup(renderer, completedFeedbackIsFinished ? tr(STR_MARKED_FINISHED) : tr(STR_MARKED_UNFINISHED));
  }

  renderer.displayBuffer();
}

size_t FileBrowserActivity::findEntry(const std::string& name) {
  if (usingIndex && fileIndex) {
    std::string raw = name;
    if (!raw.empty() && raw.back() == '/') raw.pop_back();
    const size_t row = fileIndex->findRowByName(raw.c_str());
    return row == SIZE_MAX ? 0 : row;
  }

  for (size_t i = 0; i < files.size(); i++)
    if (files[i] == name) return i;
  return 0;
}
