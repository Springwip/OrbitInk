#pragma once

#include <I18n.h>

#include <string>
#include <vector>

#include "activities/Activity.h"
#include "activities/ScreenTransitionRefresh.h"
#include "components/OptionPopup.h"
#include "util/DictionaryCatalog.h"

// Lists OrbitInk's dictionaries (DictionaryCatalog) over Wi-Fi, downloads the chosen one, unpacks it
// into the dictionaries folder and selects it. Runs from its own network boot, like the hyphenation packs.
class DictionaryDownloadActivity final : public Activity {
 public:
  DictionaryDownloadActivity(GfxRenderer& renderer, MappedInputManager& input);
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return busy_; }
  bool requiresFreshBackdrop() const override { return true; }
  bool allowPowerAsConfirmInReaderMode() const override { return true; }

 private:
  enum class Pending { None, List, Install, Exit };
  std::vector<DictionaryCatalog::Edition> editions_;
  size_t edition_ = 0;  // the chosen one
  Pending pending_ = Pending::None;
  bool busy_ = false;
  ScreenTransitionRefresh refresh_;
  bool cancelled_ = false;
  OptionPopup popup_;
  StrId phase_ = StrId::STR_LOADING;
  char progress_[64] = {};
  uint32_t lastProgressAt_ = 0;

  bool pollCancel();
  void showBusy(StrId phase);
  void progress(size_t done, size_t total);
  void showResult(StrId message, bool retry);
  static std::string findRoot();
  void loadList();
  void showList();
  void install();
  // Each step returns STR_OK, or the message that says what went wrong.
  StrId download(const std::string& archive);
  StrId unpack(const std::string& archive, const std::string& root);
  static bool matchesDigest(const std::string& path, void* context);
};
