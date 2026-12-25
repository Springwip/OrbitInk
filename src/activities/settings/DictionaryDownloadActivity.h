#pragma once

#include <I18n.h>

#include <iterator>
#include <string>

#include "activities/Activity.h"
#include "activities/ScreenTransitionRefresh.h"
#include "components/OptionPopup.h"
#include "util/DictionaryCatalog.h"

// Downloads one of OrbitInk's dictionaries (DictionaryCatalog) over Wi-Fi, unpacks it into the
// dictionaries folder and selects it. Runs from its own network boot, like the hyphenation packs.
class DictionaryDownloadActivity final : public Activity {
 public:
  DictionaryDownloadActivity(GfxRenderer& renderer, MappedInputManager& input, uint32_t payload);
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return busy_; }
  bool requiresFreshBackdrop() const override { return true; }
  bool allowPowerAsConfirmInReaderMode() const override { return true; }

  // The network boot payload: the edition to install, by its place in the catalog.
  static bool validBootPayload(const uint32_t payload) { return payload < std::size(DictionaryCatalog::EDITIONS); }

 private:
  enum class Pending { None, Install, Exit };
  uint32_t edition_;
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
  void install();
  // Each step returns STR_OK, or the message that says what went wrong.
  StrId download(const std::string& archive);
  StrId unpack(const std::string& archive, const std::string& root);
  static bool matchesDigest(const std::string& path, void* context);
};
