#pragma once

#include <I18n.h>

#include <string>
#include <vector>

#include "activities/Activity.h"
#include "activities/ScreenTransitionRefresh.h"
#include "components/OptionPopup.h"
#include "util/DownloadCatalog.h"

// Lists what one folder of OrbitInk-Assets offers (DownloadCatalog) over Wi-Fi, downloads the chosen
// file and checks it. Runs from its own network boot, like the hyphenation packs. The derived
// activities say where the files go: dictionaries and interface languages.
class CatalogDownloadActivity : public Activity {
 public:
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return busy_; }
  bool requiresFreshBackdrop() const override { return true; }
  bool allowPowerAsConfirmInReaderMode() const override { return true; }

 protected:
  struct Source {
    StrId title;
    StrId listTitle;
    const char* list;       // "<list>.json", and the name of its rows
    const char* extension;  // of the files
    const char* baseUrl;
    const char* simulatorUrl;  // environment variable that replaces baseUrl in the simulator
  };
  enum class Installed { No, Older, Yes };

  CatalogDownloadActivity(const char* name, GfxRenderer& renderer, MappedInputManager& input, const Source& source);

  // The folder of the card that receives the files. A download waits there under a hidden name.
  virtual std::string folder() = 0;
  virtual Installed installed(const std::string& root, const DownloadCatalog::Edition& edition) = 0;
  // Installs the checked file: STR_OK, or the message that says what went wrong.
  virtual StrId place(const std::string& archive, const std::string& root, const DownloadCatalog::Edition& edition) = 0;
  // Removes what a cancelled place() left.
  virtual void discard(const std::string& root, const DownloadCatalog::Edition& edition) = 0;

  // Whether the list names another file than the one installed, whose digest was kept in digestPath.
  static bool replacedSince(const std::string& digestPath, const DownloadCatalog::Edition& edition);
  bool pollCancel();
  bool cancelled() const { return cancelled_; }
  void showBusy(StrId phase);
  void progress(size_t done, size_t total);

 private:
#ifdef SIMULATOR
  friend struct OpdsCatalogSmokeTest;
#endif
  enum class Pending { None, List, Install, Exit };
  const Source source_;
  std::vector<DownloadCatalog::Edition> editions_;
  size_t edition_ = 0;  // the chosen one
  Pending pending_ = Pending::None;
  bool busy_ = false;
  ScreenTransitionRefresh refresh_;
  bool cancelled_ = false;
  OptionPopup popup_;
  StrId phase_ = StrId::STR_LOADING;
  bool page_ = false;  // the task shows as a DownloadPage, not in popup_
  char progress_[64] = {};
  size_t done_ = 0;
  size_t total_ = 0;
  uint32_t lastProgressAt_ = 0;

  std::string baseUrl() const;
  void showResult(StrId message, bool retry);
  void loadList();
  void showList();
  void install();
  StrId download(const std::string& archive);
  static bool matchesDigest(const std::string& path, void* context);
};
