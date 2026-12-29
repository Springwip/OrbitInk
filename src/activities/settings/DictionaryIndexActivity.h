#pragma once

#include <cstdint>
#include <string>

#include "activities/Activity.h"
#include "components/themes/BaseTheme.h"

// Builds a dictionary's quick index right after it is chosen or installed, so that its
// first lookup in a book does not wait for it. Full screen: the dictionary's name, a
// progress bar over the bytes scanned, and Back to stop. Stopping is harmless: the index
// is then built at the first lookup, as before. Finishes by itself when done.
class DictionaryIndexActivity final : public Activity {
 public:
  // basePath: the dictionary's folder + "/" + its .idx stem (Dictionary::basePathInFolder).
  DictionaryIndexActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string basePath,
                          std::string name);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return state == State::Indexing; }
  bool skipLoopDelay() override { return state == State::Indexing; }

 private:
  enum class State : uint8_t { Starting, Indexing, Done, Failed };

  std::string basePath;
  std::string dictionaryName;
  State state = State::Starting;
  uint32_t done = 0;
  uint32_t total = 0;
  int renderedPercent = -1;
  unsigned long lastRenderMs = 0;
  unsigned long finishedAtMs = 0;
  bool cancelRequested = false;

  // R3 06-dictionary indexing state (BookOrbit theme on a portrait touch reader).
  bool r3Layout = false;
  Rect r3ButtonRect() const;
  bool backTapped() const;
  void renderR3();

  void run();
  static void onIndexProgress(void* ctx, uint32_t done, uint32_t total);
  static bool shouldCancel(void* ctx);
};
