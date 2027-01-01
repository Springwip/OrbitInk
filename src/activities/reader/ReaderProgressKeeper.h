#pragma once

#include <atomic>
#include <cstdint>

#include "ReaderProgressSaveDebouncer.h"

// When the EPUB reader writes its reading position: the last position written, the save
// debouncer, and the PSRAM boards' hand-off of a due save from render() to the idle loop.
// The reader keeps the writing itself (progress file, Home percent, sync mark) and the
// checks that need the reader (footnote preview, input, render lock).
class ReaderProgressKeeper {
 public:
  // Renders that may hand a due save to the idle loop before render() saves again itself.
  static constexpr uint8_t MAX_DEFERRED_SAVE_RENDERS = 3;
  // The idle loop saves only after this long without a render: page flipping comes first.
  static constexpr unsigned long IDLE_SAVE_QUIET_MS = 400;

  enum class Decision : uint8_t { Skip, DeferToIdle, SaveNow };

  // Whether a rendered position differs from the last one written. render() also runs on
  // menu, bookmark and screenshot re-renders, which must not repeat the same write.
  bool differsFromSaved(const int spineIndex, const int page, const int pageCount) const {
    return spineIndex != lastSavedSpineIndex || page != lastSavedPage || pageCount != lastSavedPageCount;
  }

  // The card did not give the saved position, so the book opened at its start: that place is
  // not written over the real one until the reader moves.
  void protectUnreadPosition() { unreadPosition = true; }
  bool keepsUnreadPosition(const int spineIndex, const int page) {
    if (!unreadPosition) return false;
    if (unreadOpenedAt == positionKey(spineIndex, page)) return true;
    unreadPosition = false;
    return false;
  }

  // A rendered position: skip it (debounced), hand it to the idle loop, or write it now.
  Decision queue(const int spineIndex, const int page, const int pageCount, const bool force,
                 const bool deferToIdleAllowed) {
    if (unreadPosition && unreadOpenedAt == UINT32_MAX) unreadOpenedAt = positionKey(spineIndex, page);
    if (!debouncer.observe(positionKey(spineIndex, page), static_cast<uint32_t>(pageCount)) && !force) {
      return Decision::Skip;
    }
    if (!force && deferToIdleAllowed && deferredRenders < MAX_DEFERRED_SAVE_RENDERS) {
      ++deferredRenders;
      idleSaveDue.store(true, std::memory_order_relaxed);
      return Decision::DeferToIdle;
    }
    return Decision::SaveNow;
  }

  // A position written to the card: pageCount as written, observedPageCount as the debouncer
  // observed it. They differ when the last chapter's estimated total is written one page past
  // the current page; the debouncer must be told the count it observed, or the save stays
  // pending and every later page rewrites it.
  void markSaved(const int spineIndex, const int page, const int pageCount, const uint32_t observedPageCount) {
    lastSavedSpineIndex = spineIndex;
    lastSavedPage = page;
    lastSavedPageCount = pageCount;
    debouncer.markPersisted(positionKey(spineIndex, page), observedPageCount);
    if (!debouncer.hasPending()) {
      idleSaveDue.store(false, std::memory_order_relaxed);
      deferredRenders = 0;
    }
  }

  bool idleSavePending() const { return idleSaveDue.load(std::memory_order_relaxed); }
  // The idle loop may write the pending position: false while pages are still being turned.
  bool takeIdleSave(const unsigned long lastRenderCompleteMs, const unsigned long now) {
    if (lastRenderCompleteMs != 0 && now - lastRenderCompleteMs < IDLE_SAVE_QUIET_MS) return false;
    idleSaveDue.store(false, std::memory_order_relaxed);
    deferredRenders = 0;
    return true;
  }

  const ReaderProgressSaveDebouncer& saveDebouncer() const { return debouncer; }
  int savedSpineIndex() const { return lastSavedSpineIndex; }
  int savedPage() const { return lastSavedPage; }
  int savedPageCount() const { return lastSavedPageCount; }
  uint8_t deferredRenderCount() const { return deferredRenders; }

 private:
  static uint32_t positionKey(const int spineIndex, const int page) {
    return (static_cast<uint32_t>(spineIndex) << 16) | static_cast<uint16_t>(page);
  }

  bool unreadPosition = false;
  uint32_t unreadOpenedAt = UINT32_MAX;
  int lastSavedSpineIndex = -1;
  int lastSavedPage = -1;
  int lastSavedPageCount = -1;
  ReaderProgressSaveDebouncer debouncer;
  // Set by the render task, read by the main loop.
  std::atomic<bool> idleSaveDue{false};
  uint8_t deferredRenders = 0;
};
