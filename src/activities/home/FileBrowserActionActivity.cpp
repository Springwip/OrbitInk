#include "FileBrowserActionActivity.h"

#include <I18n.h>

#include "components/MenuPage.h"
#include "components/OrbitInkTokens.h"

namespace {
bool isBookAction(const FileBrowserAction action) {
  switch (action) {
    case FileBrowserAction::DeleteCache:
    case FileBrowserAction::ToggleCompleted:
    case FileBrowserAction::RemoveFromRecents:
    case FileBrowserAction::EpubRenderMode:
    case FileBrowserAction::ReadingStats:
    case FileBrowserAction::SyncProgress:
    case FileBrowserAction::Download:
    case FileBrowserAction::Redownload:
    case FileBrowserAction::RateBook:
      return true;
    default:
      return false;
  }
}

const freeink::Icon& actionIcon(const FileBrowserAction action) {
  switch (action) {
    case FileBrowserAction::Delete:
    case FileBrowserAction::DeleteSelection:
      return ORBITINK_ICON(warning);
    case FileBrowserAction::PinFavorite:
    case FileBrowserAction::UnpinFavorite:
    case FileBrowserAction::SetSleepFolder:
    case FileBrowserAction::ClearSleepFolder:
      return ORBITINK_ICON(lock);
    case FileBrowserAction::PinBootFavorite:
    case FileBrowserAction::UnpinBootFavorite:
      return ORBITINK_ICON(power);
    case FileBrowserAction::DeleteCache:
      return ORBITINK_ICON(storage);
    case FileBrowserAction::ToggleCompleted:
      return ORBITINK_ICON(finished);
    case FileBrowserAction::RemoveFromRecents:
      return ORBITINK_ICON(reading);
    case FileBrowserAction::DeleteStats:
    case FileBrowserAction::ReadingStats:
    case FileBrowserAction::ToggleBookStatsTracking:
      return ORBITINK_ICON(stats);
    case FileBrowserAction::ViewBookmarks:
    case FileBrowserAction::DeleteBookmarks:
      return ORBITINK_ICON(bookmark);
    case FileBrowserAction::ViewClippings:
    case FileBrowserAction::DeleteClippings:
      return ORBITINK_ICON(annotations);
    case FileBrowserAction::EpubRenderMode:
      return ORBITINK_ICON(display);
    case FileBrowserAction::ResetReaderSettings:
      return ORBITINK_ICON(controls);
    case FileBrowserAction::SendNearby:
    case FileBrowserAction::MoveSelection:
      return ORBITINK_ICON(transfer);
    case FileBrowserAction::Rename:
      return ORBITINK_ICON(keyboard);
    case FileBrowserAction::UploadFolderProgress:
      return ORBITINK_ICON(upload);
    case FileBrowserAction::SyncProgress:
      return ORBITINK_ICON(sync);
    case FileBrowserAction::Open:
      return ORBITINK_ICON(book);
    case FileBrowserAction::Download:
    case FileBrowserAction::Redownload:
      return ORBITINK_ICON(download);
    case FileBrowserAction::SelectItems:
    case FileBrowserAction::SelectAll:
      return ORBITINK_ICON(check);
    case FileBrowserAction::CancelSelection:
    case FileBrowserAction::ToggleAbandoned:
      return ORBITINK_ICON(close);
    case FileBrowserAction::ResetReading:
      return ORBITINK_ICON(refresh);
    case FileBrowserAction::RateBook:
      return ORBITINK_ICON(goal);
  }
  return ORBITINK_ICON(more);
}
}  // namespace

FileBrowserActionActivity::FileBrowserActionActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                     std::string title, std::vector<MenuItem> items,
                                                     const bool ignoreInitialConfirmRelease,
                                                     const bool ignoreOpeningTouchRelease)
    : Activity("FileBrowserAction", renderer, mappedInput),
      title(std::move(title)),
      items(std::move(items)),
      ignoreConfirmRelease(ignoreInitialConfirmRelease),
      ignoreOpeningTouchRelease(ignoreOpeningTouchRelease) {}

void FileBrowserActionActivity::onEnter() {
  Activity::onEnter();
  // Context menus are modal overlays: a tap on the dimmed image/list area
  // should close the menu instead of requiring the Back button.
  optionPopup.setDismissOnOutsideTouchDown(true);
  // List long-presses open this activity while the finger is still down. The
  // image viewer instead opens it after consuming a completed photo tap, so
  // it must accept the first deliberate option tap.
  if (ignoreOpeningTouchRelease) {
    int touchX = 0;
    int touchY = 0;
    ignoreTouchRelease = mappedInput.isScreenTouchHeld(touchX, touchY);
  }
  const bool page = MenuPage::applies(renderer);
  std::vector<std::string> values(items.size());
  std::vector<const freeink::Icon*> icons(items.size());
  optionLabels.resize(items.size());
  bool bookMenu = false;
  for (size_t i = 0; i < items.size(); ++i) {
    const MenuItem& item = items[i];
    optionLabels[i] = I18N.get(item.labelId);
    icons[i] = &actionIcon(item.action);
    bookMenu = bookMenu || isBookAction(item.action);
    if (!item.valueId) continue;
    // The page has a column for the value; a dialog writes it after the label.
    if (page) {
      values[i] = I18N.get(*item.valueId);
    } else {
      optionLabels[i] += std::string(tr(STR_LABEL_COLON)) + " " + I18N.get(*item.valueId);
    }
  }
  const char* pageTitle = bookMenu ? tr(STR_BOOK_ACTIONS) : tr(STR_ACTIONS_TITLE);
  optionPopup.show(page ? pageTitle : title.c_str(), optionLabels, -1, [this](const int index) {
    if (index < 0 || index >= static_cast<int>(items.size())) return;
    selectionMade = true;
    setResult(FileBrowserActionResult{static_cast<int>(items[index].action)});
    finish();
  });
  // What the actions are about, in the small line under the page's title; "Book actions" says it.
  optionPopup.setPageText({}, bookMenu ? std::string() : title);
  optionPopup.setIcons(std::move(icons));
  optionPopup.setRowValues(std::move(values));
  // A book's actions have no current choice: opened by a long press, no row is highlighted.
  optionPopup.hideFocusWhenTouchOpened();
  requestUpdate();
}

void FileBrowserActionActivity::finishCancelled() {
  ActivityResult result;
  result.isCancelled = true;
  setResult(std::move(result));
  finish();
}

void FileBrowserActionActivity::loop() {
  if (ignoreTouchRelease) {
    // The caller may suppress the long-press tap before opening us. Clear that
    // one-shot suppression while consuming the opening contact, so it cannot
    // discard the user's first deliberate option tap.
    int touchX = 0;
    int touchY = 0;
    (void)mappedInput.wasScreenTapped(touchX, touchY);
    if (mappedInput.wasScreenTouchReleased()) {
      ignoreTouchRelease = false;
    }
    return;
  }

  if (ignoreConfirmRelease) {
    const bool confirmReleased = mappedInput.wasReleased(MappedInputManager::Button::Confirm);
    if (confirmReleased || !mappedInput.isPressed(MappedInputManager::Button::Confirm)) {
      ignoreConfirmRelease = false;
      return;
    }
  }

  optionPopup.handleInput(mappedInput, [this] { requestUpdate(); });
  if (!optionPopup.isActive() && !selectionMade) finishCancelled();
}

void FileBrowserActionActivity::render(RenderLock&&) { optionPopup.processRender(renderer, mappedInput); }
