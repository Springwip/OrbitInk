#ifdef SIMULATOR
#include "AssetDownloadSmokeTest.h"

#include <Epub/hyphenation/LanguageRegistry.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <StoragePaths.h>
#include <WiFi.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "HyphenationPackStore.h"
#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "WifiCredentialStore.h"
#include "activities/ActivityManager.h"
#include "activities/reader/EpubReaderUtils.h"
#include "activities/settings/AssetDownloadActivity.h"
#include "activities/settings/HyphenationManagerActivity.h"
#include "network/AssetCatalogSignature.h"
#include "network/AssetDownloadService.h"

extern ActivityManager activityManager;
extern GfxRenderer renderer;
extern MappedInputManager mappedInputManager;

// Host-only functional integration. HTTP responses come from a disposable mock
// root; neither .invalid hosts nor simulator TLS qualify a production endpoint.
struct AssetDownloadSmokeTest {
  using Result = AssetDownloadService::Result;
  using Status = AssetDownloadService::Status;
  using Button = MappedInputManager::Button;
  unsigned phase = 0, inputPhase = 0, settle = 0, managerPhase = 0, updatePhase = 0;
  bool seen = false;
  int touchX = 0, touchY = 0;
  bool touching = false;
  int initialStage = -1;
  Button button = Button::Confirm;
  AssetDownloadService::Source source;
  std::string editedHash;

  static void require(bool condition, const char* message) {
    if (condition) return;
    LOG_ERR("SMOKE", "Asset downloads: %s", message);
    std::_Exit(2);
  }
  static const char* originalUi() { return std::getenv("ORBITINK_ASSET_SMOKE_UI"); }
  static int stage() {
    const char* value = std::getenv("ORBITINK_ASSET_SMOKE_STAGE");
    return value ? std::atoi(value) : 0;
  }
  static void capture(const char* name) {
    const char* output = std::getenv("ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_CAPTURES");
    if (!output) return;
    activityManager.requestUpdateAndWait();
    RenderLock lock;
    std::filesystem::create_directories(output);
    const auto path = std::filesystem::path(output) / (std::string(name) + ".pgm");
    FILE* image = std::fopen(path.c_str(), "wb");
    require(image, "cannot save capture");
    const int width = renderer.getScreenWidth(), height = renderer.getScreenHeight();
    std::fprintf(image, "P5\n%d %d\n255\n", width, height);
    for (int y = 0; y < height; ++y)
      for (int x = 0; x < width; ++x) std::fputc(renderer.isPixelBlack(x, y) ? 0 : 255, image);
    require(std::fclose(image) == 0, "capture close failed");
  }
  static void checkProgress() {
    require(APP_STATE.openEpubPath == std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK"), "book context changed");
    std::ifstream input("fs_" ORBITINK_DATA_DIR "/asset-progress-sentinel", std::ios::binary);
    std::string value;
    std::getline(input, value);
    require(value == "book progress retained", "progress sentinel changed");
    EpubReaderUtils::Progress progress;
    const auto progressPath = Epub::cachePathForFilePath(APP_STATE.openEpubPath, ORBITINK_DATA_DIR) + "/progress.bin";
    require(EpubReaderUtils::readProgressFile("SMOKE", progressPath, progress) && progress.spineIndex == 1 &&
                progress.pageNumber == 2 && progress.pageCount == 10 && progress.hasVisibleTextOffset &&
                progress.visibleTextOffset == 1234,
            "EPUB reading position changed");
  }
  // A download alone changes neither the interface language nor the active hyphenation.
  static void unchanged(bool installed) {
    require(originalUi() && !std::strcmp(I18N.getCode(), originalUi()), "download changed active UI language");
    require(HyphenationPackStore::isInstalled("de") == installed, "download changed active hyphenation");
    checkProgress();
  }
  void tap(Button value) {
    button = value;
    inputPhase = 1;
  }
  void tapPopup(OptionPopup& popup, int index) {
    if (!mappedInputManager.hasTouchHardware()) {
      tap(Button::Confirm);
      return;
    }
    activityManager.requestUpdateAndWait();
    const auto hit = popup.simulatorOptionRect(index);
    require(hit.width > 0 && hit.height > 0, "touch option bounds missing");
    touchX = hit.x + hit.width / 2;
    touchY = hit.y + hit.height / 2;
    touching = true;
    inputPhase = 1;
  }
  void tapOption(AssetDownloadActivity& activity, int index) { tapPopup(activity.popup_, index); }
  static void captureMatrix(const char* name) {
    const auto scale = SETTINGS.uiScale;
    const auto orientation = renderer.getOrientation();
    for (uint8_t value : {CrossPointSettings::UI_SCALE_SMALL, CrossPointSettings::UI_SCALE_LARGE}) {
      for (auto rotation : {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise}) {
        {
          RenderLock lock;
          SETTINGS.uiScale = value;
          renderer.setOrientation(rotation);
        }
        const auto file =
            std::string(name) + "-scale-" + std::to_string(value) + "-rotation-" + std::to_string(rotation);
        capture(file.c_str());
      }
    }
    {
      RenderLock lock;
      SETTINGS.uiScale = scale;
      renderer.setOrientation(orientation);
    }
    activityManager.requestUpdateAndWait();
  }
  bool inputTick() {
    if (inputPhase == 1) {
      if (touching)
        mappedInputManager.simulatorInjectTouchDown(touchX, touchY);
      else
        mappedInputManager.simulatorInjectPress(button);
      inputPhase = 2;
      return true;
    }
    if (inputPhase == 2) {
      if (touching)
        mappedInputManager.simulatorInjectTouchRelease(touchX, touchY);
      else
        mappedInputManager.simulatorInjectRelease(button);
      touching = false;
      inputPhase = 0;
      settle = 4;
      return true;
    }
    if (settle) {
      --settle;
      return true;
    }
    return false;
  }
  static bool ready(const AssetDownloadActivity& activity) {
    return !activity.busy_ && activity.pending_ == AssetDownloadActivity::Pending::None && activity.popup_.isActive();
  }
  static uint8_t germanIndex() {
    const auto languages = getLanguageEntries();
    for (size_t i = 0; i < languages.size; ++i)
      if (!std::strcmp(languages.data[i].primaryTag, "de")) return static_cast<uint8_t>(i);
    require(false, "German missing from language registry");
    return 0;
  }
  static void startNetwork(const char* nextStage) {
    setenv("ORBITINK_ASSET_SMOKE_STAGE", nextStage, 1);
    RenderLock lock;
    silentRestartToNetwork(NetworkBootTarget::DOWNLOAD_ASSETS, AssetDownloadActivity::bootPayload(germanIndex()));
  }
  static std::string localHyphenationSource() {
    std::ifstream input("fs_" ORBITINK_EXTRA_DIR "/hyphenation/hyph-de.cphyph", std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
  }
  static void success() {
    LOG_INF(
        "SMOKE",
        "Simulator smoke test passed: asset downloads, real SHA/format validation, source status, overwrite Cancel, "
        "collision/cancellation/corruption preservation, explicit activation reboots to Home (mock HTTP only)");
    std::_Exit(0);
  }
  Result discover(AssetDownloadActivity& activity) {
    return AssetDownloadService::discover(activity.selection_.entry, source);
  }
  Result download(AssetDownloadActivity& activity, bool approved = false,
                  const AssetDownloadService::Callbacks& callbacks = {}) {
    return AssetDownloadService::download(activity.selection_, activity.selection_.entry, activity.endpoints_, approved,
                                          callbacks);
  }
  static std::filesystem::path companionRoot(const AssetCatalog::Metadata& catalog, const AssetCatalog::Entry& entry) {
    return std::filesystem::path("fs_" ORBITINK_DATA_DIR "/asset-sources") / entry.sha256 / catalog.revision;
  }
  static std::filesystem::path mockSnapshot(const AssetCatalog::Metadata& catalog) {
    return std::filesystem::path(std::getenv("CROSSINK_SIM_HTTP_MOCK_ROOT")) / "snapshots" / catalog.revision;
  }
  static std::filesystem::path expectation(const AssetCatalog::Entry& entry) {
    return std::filesystem::path("asset-expected") / (std::string("hyphenation-") + entry.code + ".txt");
  }
  static std::string firstCompanion(const AssetCatalog::Metadata& catalog, const AssetCatalog::Entry& entry) {
    std::ifstream list(expectation(entry));
    std::string relative;
    require(bool(std::getline(list, relative)) && relative.rfind("source/", 0) == 0, "companion fixture list missing");
    return relative;
  }
  static bool sameFile(const std::filesystem::path& left, const std::filesystem::path& right) {
    // Host-only test comparison; firmware verification streams through its own
    // bounded SHA buffer. Compare every byte, including opaque source archives.
    std::ifstream a(left, std::ios::binary), b(right, std::ios::binary);
    if (!a || !b) return false;
    std::array<char, 4096> x{}, y{};
    do {
      a.read(x.data(), x.size());
      b.read(y.data(), y.size());
      if (a.gcount() != b.gcount() || std::memcmp(x.data(), y.data(), a.gcount())) return false;
    } while (a.gcount());
    return a.eof() && b.eof();
  }
  static void delivered(const AssetCatalog::Metadata& catalog, const AssetCatalog::Entry& entry) {
    const auto root = companionRoot(catalog, entry);
    require(std::filesystem::is_regular_file(root / "complete.txt"),
            "payload reported complete without companion marker");
    std::ifstream list(expectation(entry));
    require(bool(list), "companion expectation list missing");
    std::string relative;
    size_t count = 0, largest = 0, archives = 0;
    while (std::getline(list, relative)) {
      require(sameFile(root / relative, mockSnapshot(catalog) / relative), "delivered companion/index bytes differ");
      const auto bytes = std::filesystem::file_size(root / relative);
      if (bytes > largest) largest = bytes;
      if (std::filesystem::path(relative).extension() == ".zip") ++archives;
      ++count;
    }
    require(count >= 3, "empty delivered companion set");
    LOG_INF("SMOKE",
            "Companion closure hyphenation/%s verified: %u files/indexes, largest %u bytes, %u opaque archives",
            entry.code, static_cast<unsigned>(count), static_cast<unsigned>(largest), static_cast<unsigned>(archives));
  }
  void companionChecks(AssetDownloadActivity& activity, bool initiallyMissing) {
    const auto& catalog = activity.selection_;
    const auto& entry = activity.selection_.entry;
    const auto root = companionRoot(catalog, entry);
    const auto relative = firstCompanion(catalog, entry);
    const auto remote = mockSnapshot(catalog) / relative;
    const auto held = remote.string() + ".test-held";
    const auto originalHash = initiallyMissing ? std::string() : std::string(source.sha256);
    std::filesystem::rename(remote, held);
    const auto missing = download(activity);
    std::filesystem::rename(held, remote);
    require(missing != Result::Ok, "missing companion reported payload complete");
    require(discover(activity) == Result::Ok &&
                (initiallyMissing ? source.status == Status::Missing : source.sha256 == originalHash),
            "missing companion published or changed payload");
    if (initiallyMissing) {
      require(!std::filesystem::exists(root / "complete.txt"), "incomplete closure published marker");
      return;
    }
    delivered(catalog, entry);  // Failed replacement retains the previous complete set.
    std::fstream corrupt(remote, std::ios::binary | std::ios::in | std::ios::out);
    char original = 0;
    require(bool(corrupt.get(original)), "cannot read companion corruption fixture");
    corrupt.seekp(0);
    corrupt.put(original ^ 1);
    corrupt.flush();
    const auto invalid = download(activity);
    corrupt.seekp(0);
    corrupt.put(original);
    corrupt.close();
    require(invalid != Result::Ok, "same-size corrupt companion accepted");
    require(discover(activity) == Result::Ok && source.sha256 == originalHash, "corrupt companion changed payload");
    delivered(catalog, entry);
    require(std::filesystem::remove(root / relative), "cannot remove local companion for repair");
    require(discover(activity) == Result::Ok && source.status == Status::Current,
            "missing companion changed payload identity");
    require(download(activity) == Result::Ok, "Current payload could not repair missing companions");
    delivered(catalog, entry);
    require(discover(activity) == Result::Ok && source.sha256 == originalHash,
            "companion repair changed payload bytes");
    unchanged(false);
  }
  void transactionChecks(AssetDownloadActivity& activity) {
    auto& entry = activity.selection_.entry;
    require(discover(activity) == Result::Ok && source.status == Status::Current, "download was not current");
    auto previous = entry;
    std::strcpy(previous.previous, entry.sha256);
    std::memset(previous.sha256, 'a', 64);
    require(AssetDownloadService::discover(previous, source) == Result::Ok && source.status == Status::Previous,
            "previous hash not classified");
    const std::string local = std::string("fs_") + source.path;
    {
      std::ofstream edited(local, std::ios::binary | std::ios::app);
      edited << "\n# local edit\n";
      require(bool(edited), "cannot seed edited source");
    }
    require(discover(activity) == Result::Ok && source.status == Status::Different, "manual bytes not classified");
    editedHash = source.sha256;
    require(download(activity) == Result::OverwriteRequired, "unknown source silently overwritten");
    unchanged(false);
  }
  void preservationChecks(AssetDownloadActivity& activity) {
    require(discover(activity) == Result::Ok && source.status == Status::Different && source.sha256 == editedHash,
            "default overwrite Confirm did not cancel");
    require(!activity.overwriteApproved_, "cancel approved replacement");
    require(download(activity, true) == Result::Ok, "approved replacement failed");
    require(discover(activity) == Result::Ok && source.status == Status::Current, "replacement not current");
    const std::string local = std::string("fs_") + source.path;
    const auto duplicate = std::filesystem::path(local).parent_path() / "duplicate.cphyph";
    std::filesystem::copy_file(local, duplicate);
    require(discover(activity) == Result::Collision && download(activity, true) == Result::Collision,
            "duplicate source accepted");
    require(std::filesystem::remove(duplicate), "cannot remove duplicate test source");
    struct Cancel {
      bool value = false;
    } cancel;
    AssetDownloadService::Callbacks callbacks;
    callbacks.context = &cancel;
    callbacks.cancelled = [](void* context) { return static_cast<Cancel*>(context)->value; };
    callbacks.progress = [](void* context, size_t done, size_t) {
      if (done) static_cast<Cancel*>(context)->value = true;
    };
    require(download(activity, false, callbacks) == Result::Cancelled, "transfer cancellation failed");
    cancel.value = false;
    callbacks.progress = nullptr;
    callbacks.verifying = [](void* context) { static_cast<Cancel*>(context)->value = true; };
    require(download(activity, false, callbacks) == Result::Cancelled, "verification cancellation failed");
    auto& entry = activity.selection_.entry;
    const auto payload = mockSnapshot(activity.selection_) / "hyphenation" / (std::string(entry.sha256) + ".cphyph");
    std::fstream mock(payload, std::ios::binary | std::ios::in | std::ios::out);
    require(bool(mock), "mock payload absent");
    char original;
    mock.seekg(-1, std::ios::end);
    mock.get(original);
    mock.seekp(-1, std::ios::end);
    mock.put(original ^ 1);
    mock.flush();
    require(download(activity) == Result::Invalid, "same-size corrupt payload accepted");
    mock.seekp(-1, std::ios::end);
    mock.put(original);
    mock.close();
    require(discover(activity) == Result::Ok && source.status == Status::Current, "failed transfer changed source");
    require(!Storage.exists((std::string(source.path) + ".old").c_str()), "successful replacement kept backup");
    companionChecks(activity, false);
    unchanged(false);
  }
  // Every other supplied catalog asset still downloads through real streaming
  // transport, SHA, format/capacity validation and SD publication.
  static std::unique_ptr<AssetCatalog::Catalog> fixtureCatalog(const AssetDownloadActivity& activity) {
    auto catalog = makeUniqueNoThrow<AssetCatalog::Catalog>();
    require(bool(catalog), "fixture catalog allocation failed");
    AssetCatalog::Options options;
    options.expectedChannel = activity.selection_.channel;
    std::ifstream input(
        std::filesystem::path(std::getenv("CROSSINK_SIM_HTTP_MOCK_ROOT")) / "catalogs/stable/hyphenation.json",
        std::ios::binary);
    require(bool(input), "fixture catalog absent");
    AssetCatalog::Parser parser(*catalog, options);
    std::array<char, 1024> bytes;
    while (input.read(bytes.data(), bytes.size()) || input.gcount())
      require(parser.feed(bytes.data(), size_t(input.gcount())), "fixture catalog parse failed");
    require(parser.finish(), "fixture catalog incomplete");
    // The companion indexes are trusted through the signed envelope, as in the real flow.
    std::ifstream signature(
        std::filesystem::path(std::getenv("CROSSINK_SIM_HTTP_MOCK_ROOT")) / "catalogs/stable/hyphenation.json.sig",
        std::ios::binary);
    char text[AssetCatalogSignature::MAX_ENVELOPE_BYTES];
    signature.read(text, sizeof(text));
    AssetCatalogSignature::Envelope envelope;
    require(signature.gcount() > 0 && !AssetCatalogSignature::verify(text, size_t(signature.gcount()), envelope) &&
                AssetCatalogSignature::decodeDigest(envelope.notices, catalog->noticesSha256) &&
                AssetCatalogSignature::decodeDigest(envelope.sources, catalog->sourcesSha256),
            "fixture catalog signature invalid");
    return catalog;
  }
  void downloadCatalog(AssetDownloadActivity* activity) {
    const auto catalog = fixtureCatalog(*activity);
    for (size_t i = 0; i < catalog->count; ++i) {
      if (!std::strcmp(catalog->entries[i].code, activity->selection_.entry.code))
        continue;  // Selected asset uses the real flow.
      const auto* language = findLanguageEntry(catalog->entries[i].code);
      if (language && language->hyphenator) continue;  // Built into the firmware: never installed from SD.
      const auto result = AssetDownloadService::download(*catalog, catalog->entries[i], activity->endpoints_, false);
      if (result != Result::Ok)
        LOG_ERR("SMOKE", "Asset %s: %s", catalog->entries[i].code, AssetDownloadService::resultName(result));
      require(result == Result::Ok, "catalog asset download failed");
      delivered(*catalog, catalog->entries[i]);
    }
  }
  // Hold back one companion so the unattended install stops at a Retry prompt,
  // where the service-level preservation checks can run before activation.
  static std::filesystem::path heldCompanion(bool hold) {
    const auto root = std::filesystem::path(std::getenv("CROSSINK_SIM_HTTP_MOCK_ROOT")) / "snapshots";
    std::ifstream list("asset-expected/hyphenation-de.txt");
    std::string relative;
    if (!std::getline(list, relative) || !std::filesystem::is_directory(root)) return {};
    for (const auto& snapshot : std::filesystem::directory_iterator(root)) {
      const auto file = snapshot.path() / relative;
      const auto held = file.string() + ".test-held";
      if (hold && std::filesystem::exists(file)) {
        std::filesystem::rename(file, held);
        return file;
      }
      if (!hold && std::filesystem::exists(held)) {
        std::filesystem::rename(held, file);
        return file;
      }
    }
    return {};
  }
  void tick() {
    if (inputTick()) return;
    if (initialStage < 0) initialStage = stage();
    const int bootStage = initialStage;
    if (bootStage == 0) {
      // Exercise the public manager before entering the online downloader.
      if (managerPhase == 0 && activityManager.isHomeActivity()) {
        activityManager.pushActivity(makeUniqueNoThrow<HyphenationManagerActivity>(renderer, mappedInputManager));
        managerPhase = 1;
        return;
      }
      if (managerPhase == 5 && activityManager.isHomeActivity()) managerPhase = 6;
      if (managerPhase > 0 && managerPhase < 6) {
        auto* manager = dynamic_cast<HyphenationManagerActivity*>(activityManager.simulatorCurrentActivity());
        if (!manager) return;
        if (managerPhase == 1) {
          require(!manager->simulatorOptionDisabled(0), "built-in English is crossed out");
          require(std::strstr(manager->simulatorLabel(2), tr(STR_HYPHENATION_INSTALL_ACTION)) &&
                      !std::strstr(manager->simulatorLabel(2), tr(STR_ASSET_USE)),
                  "missing pack has no Install action");
          captureMatrix("hyphenation-manager-missing");
          tapPopup(manager->popup_, 0);
          managerPhase = 2;
        } else if (managerPhase == 2) {
          require(manager->popup_.isActive() && manager->pending_ == HyphenationManagerActivity::Pending::None &&
                      !HyphenationPackStore::isInstalled("en") && WiFi.getMode() == WIFI_OFF,
                  "English selection triggered an action");
          // French is built in too: a tap on its row must also leave the list open
          // (only one built-in row used to be inert, and the screen went blank).
          require(std::strstr(manager->simulatorLabel(1), tr(STR_HYPHENATION_BUILT_IN)) &&
                      !manager->simulatorOptionDisabled(1),
                  "built-in French row missing or crossed out");
          tapPopup(manager->popup_, 1);
          managerPhase = 3;
        } else if (managerPhase == 3) {
          require(manager->popup_.isActive() && manager->pending_ == HyphenationManagerActivity::Pending::None &&
                      WiFi.getMode() == WIFI_OFF,
                  "French selection closed the list");
          captureMatrix("hyphenation-manager-built-in-tapped");
          tap(Button::Back);
          managerPhase = 5;
        } else {
          managerPhase = 6;
        }
        return;
      }
      if (managerPhase >= 7) {
        // Selecting a missing pack goes straight to the network boot, with no confirmation popup.
        auto* manager = dynamic_cast<HyphenationManagerActivity*>(activityManager.simulatorCurrentActivity());
        if (!manager || managerPhase > 7 || manager->pending_ != HyphenationManagerActivity::Pending::None) return;
        require(std::strstr(manager->simulatorLabel(2), tr(STR_HYPHENATION_INSTALL_ACTION)),
                "German is not offered as Install");
        setenv("ORBITINK_ASSET_SMOKE_STAGE", "1", 1);
        tapPopup(manager->popup_, 2);
        managerPhase = 8;
        return;
      }
      if (!activityManager.isHomeActivity()) return;
      require(std::getenv("CROSSINK_SIM_HTTP_MOCK_ROOT"), "requires isolated HTTP mock root");
      setenv("ORBITINK_ASSET_SMOKE_UI", I18N.getCode(), 1);
      require(WIFI_STORE.addCredential("asset-smoke", ""), "cannot save synthetic open Wi-Fi fixture");
      WIFI_STORE.setLastConnectedSsid("asset-smoke");
      APP_STATE.openEpubPath = std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK");
      require(APP_STATE.saveToFile(), "cannot save book context");
      std::ofstream("fs_" ORBITINK_DATA_DIR "/asset-progress-sentinel") << "book progress retained\n";
      const auto cache = Epub::cachePathForFilePath(APP_STATE.openEpubPath, ORBITINK_DATA_DIR);
      require(Storage.ensureDirectoryExists(cache.c_str()), "cannot create EPUB progress fixture");
      FsFile progressFile;
      require(Storage.openFileForWrite("SMOKE", cache + "/progress.bin", progressFile),
              "cannot open EPUB progress fixture");
      const uint8_t position[] = {1, 0, 2, 0, 10, 0, 0xd2, 4, 0, 0};
      require(progressFile.write(position, sizeof(position)) == sizeof(position) && progressFile.sync() &&
                  progressFile.close(),
              "cannot persist EPUB progress fixture");
      // Hold back one companion so the first install stops at Retry, where the
      // service-level preservation checks run before the real activation.
      if (!std::getenv("ORBITINK_ASSET_SMOKE_EMPTY_CATALOG"))
        require(!heldCompanion(true).empty(), "no companion to hold");
      activityManager.pushActivity(makeUniqueNoThrow<HyphenationManagerActivity>(renderer, mappedInputManager, "de"));
      managerPhase = 7;
      return;
    }
    if (bootStage == 2 && updatePhase > 0) {
      // Installed packs offer Update / Delete / Cancel; Update goes straight to the network boot.
      auto* manager = dynamic_cast<HyphenationManagerActivity*>(activityManager.simulatorCurrentActivity());
      if (!manager || updatePhase >= 5 || manager->pending_ != HyphenationManagerActivity::Pending::None ||
          !manager->popup_.isActive())
        return;
      if (updatePhase == 1) {
        require(std::strstr(manager->simulatorLabel(2), tr(STR_INSTALLED)), "installed pack is not labelled Installed");
        captureMatrix("hyphenation-manager-installed");
        tapPopup(manager->popup_, 2);
        updatePhase = 2;
        return;
      }
      if (std::strcmp(manager->simulatorOptionLabel(0), tr(STR_UPDATE))) return;  // List still showing.
      if (updatePhase == 2) {
        require(!std::strcmp(manager->simulatorOptionLabel(1), tr(STR_DELETE)) &&
                    !std::strcmp(manager->simulatorOptionLabel(2), tr(STR_CANCEL)),
                "installed pack does not offer Update, Delete and Cancel");
        captureMatrix("hyphenation-manager-actions");
      }
      if (mappedInputManager.hasTouchHardware() || updatePhase == 4) {
        setenv("ORBITINK_ASSET_SMOKE_STAGE", "7", 1);
        if (mappedInputManager.hasTouchHardware())
          tapPopup(manager->popup_, 0);
        else
          tap(Button::Confirm);
        updatePhase = 5;
      } else {
        tap(Button::Up);  // Default Cancel -> Delete -> Update.
        ++updatePhase;
      }
      return;
    }
    if (bootStage == 2) {
      if (!activityManager.isHomeActivity()) return;
      require(HyphenationPackStore::isInstalled("de"), "hyphenation activation did not persist");
      checkProgress();
      require(!std::strcmp(I18N.getCode(), originalUi()), "hyphenation activation changed UI locale");
      capture("assets-hyphenation-home");
      activityManager.pushActivity(makeUniqueNoThrow<HyphenationManagerActivity>(renderer, mappedInputManager, "de"));
      updatePhase = 1;
      return;
    }
    const bool expectEmpty = bootStage == 1 && std::getenv("ORBITINK_ASSET_SMOKE_EMPTY_CATALOG");
    if (expectEmpty && phase == 1 && activityManager.isHomeActivity()) {
      unchanged(false);
      LOG_INF("SMOKE", "Simulator smoke test passed: empty catalog exits to Home without transfer or activation");
      std::_Exit(0);
    }
    auto* activity = dynamic_cast<AssetDownloadActivity*>(activityManager.simulatorCurrentActivity());
    if (bootStage == 1 && !expectEmpty) {
      // A held-back companion stops the unattended install at Retry: run the service-level
      // preservation checks there, then Retry downloads, activates and restarts to Home.
      if (!activity) {
        require(!(phase > 0 && activityManager.isHomeActivity()), "hyphenation install exited without activating");
        return;
      }
      if (!ready(*activity) || phase >= 2) return;
      if (phase == 0) {
        require(activity->catalogReady_ && activity->simulatorLastError_ == StrId::STR_DOWNLOAD_FAILED &&
                    !std::strcmp(activity->popup_.simulatorOptionLabel(1), tr(STR_RETRY)),
                "held companion did not stop the install at Retry");
        require(!heldCompanion(false).empty(), "held companion not restored");
        unchanged(false);
        companionChecks(*activity, true);
        require(download(*activity) == Result::Ok, "download failed after companion restored");
        require(discover(*activity) == Result::Ok && source.status == Status::Current, "download was not current");
        delivered(activity->selection_, activity->selection_.entry);
        transactionChecks(*activity);
        preservationChecks(*activity);
        setenv("ORBITINK_ASSET_SMOKE_STAGE", "2", 1);
        if (mappedInputManager.hasTouchHardware()) {
          tapOption(*activity, 1);
          phase = 2;
        } else {
          tap(Button::Down);  // Cancel -> Retry.
          phase = 1;
        }
        return;
      }
      tapOption(*activity, 1);
      phase = 2;
      return;
    }
    if (bootStage == 7 || bootStage == 10 || bootStage == 11) {
      if (!activity) {
        if (phase < (bootStage == 11 ? 3u : 1u) || !activityManager.isHomeActivity()) return;
        require(HyphenationPackStore::isInstalled("de"), "hyphenation pack lost");
        checkProgress();
        const bool edited = localHyphenationSource().find("# local edit") != std::string::npos;
        if (bootStage == 7) {
          std::ofstream("fs_" ORBITINK_EXTRA_DIR "/hyphenation/hyph-de.cphyph", std::ios::binary | std::ios::app)
              << "\n# local edit\n";
          startNetwork("10");
        } else if (bootStage == 10) {
          require(edited, "overwrite Cancel replaced the edited source");
          startNetwork("11");
        } else {
          require(!edited, "approved overwrite kept the edited source");
          success();
        }
        return;
      }
      if (!ready(*activity) || (bootStage == 11 ? phase >= 3 : phase != 0 && bootStage != 11)) return;
      const bool info = activity->simulatorLastError_ == StrId::STR_ASSET_CURRENT;
      if (bootStage == 10 || (bootStage == 11 && phase < 2)) {
        require(!info && !std::strcmp(activity->popup_.simulatorOptionLabel(0), tr(STR_CANCEL)) &&
                    !std::strcmp(activity->popup_.simulatorOptionLabel(1), tr(STR_DOWNLOAD)),
                "edited source did not ask before overwrite");
        require(HyphenationPackStore::isInstalled("de"), "overwrite prompt changed active hyphenation");
        if (bootStage == 10) {
          captureMatrix("assets-hyphenation-overwrite");
          tapOption(*activity, 0);
          phase = 1;
        } else if (!mappedInputManager.hasTouchHardware() && phase == 0) {
          tap(Button::Down);
          phase = 1;
        } else {
          tapOption(*activity, 1);
          phase = 2;
        }
        return;
      }
      if (bootStage == 11 && phase != 2) return;
      require(info && activity->catalogReady_, "Unchanged install not reported");
      require(HyphenationPackStore::isInstalled("de"), "unchanged install removed the pack");
      checkProgress();
      if (bootStage == 7) {
        downloadCatalog(activity);
        delivered(activity->selection_, activity->selection_.entry);
        captureMatrix("assets-hyphenation-unchanged");
      }
      tapOption(*activity, 0);  // OK exits to Home.
      phase = bootStage == 11 ? 3 : 1;
      return;
    }
    if (!activity || !ready(*activity)) return;
    if (expectEmpty) {
      require(!activity->catalogReady_ && !activity->selection_.entry.bytes &&
                  activity->simulatorLastError_ == StrId::STR_ASSET_UNAVAILABLE,
              "empty catalog reported an invalid catalog or network failure");
      require(!Storage.exists(ORBITINK_EXTRA_DIR "/hyphenation/hyph-de.cphyph"), "empty catalog downloaded a source");
      unchanged(false);
      require(phase == 0, "empty catalog exit did not return Home");
      captureMatrix("assets-empty-catalog");
      ++phase;
      tapOption(*activity, 0);
      return;
    }
  }
};

bool tickAssetDownloadSmokeTest() {
  if (!std::getenv("ORBITINK_SIMULATOR_SMOKE_ASSET_DOWNLOADS")) return false;
  static AssetDownloadSmokeTest smoke;
  smoke.tick();
  return true;
}
#endif
