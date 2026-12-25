#include "DictionaryDownloadActivity.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <WiFi.h>
#include <ZipFile.h>
#include <mbedtls/sha256.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "MappedInputManager.h"
#include "SdCardFontSystem.h"
#include "SilentRestart.h"
#include "activities/network/WifiSelectionActivity.h"
#include "components/TouchHeaderBackButton.h"
#include "network/AssetDownloadTransport.h"
#include "network/HttpDownloader.h"
#include "util/Dictionary.h"
#include "util/DictionaryRegistry.h"
#include "util/ProgressFramePacer.h"
#include "util/StringUtils.h"

// The archives are fixed files on OrbitInk's own GitHub Pages site. The firmware carries their
// size and SHA-256, so a changed or damaged file is refused; a new edition gets a new folder.
// They are made by scripts/build_french_dictionary.py.
#ifndef DICTIONARY_DOWNLOAD_BASE_URL
#define DICTIONARY_DOWNLOAD_BASE_URL "https://springwip.github.io/OrbitInk/dictionaries/20261201/"
#endif

namespace {
struct Edition {
  const char* name;  // folder, file stem and archive name
  size_t bytes;
  const char* sha256;
};
constexpr Edition EDITIONS[] = {
    {"wiktionnaire-fr", 50617852, "df38b447c626e8dfd2c104af4caff4438c0c9b83060725516de2e79b673e5730"},
    {"wiktionnaire-fr-leger", 26906641, "8e3437394da2c471ed70fdeefe2e27c20b954729731f634aeb33b73decd91130"},
};
// The .idx comes last: a folder without it is not offered as a dictionary.
constexpr const char* FILES[] = {".dict.dz", ".syn", ".syn.oft", ".idx.oft", ".ifo", ".txt", ".idx"};
std::string baseUrl() {
#ifdef SIMULATOR
  if (const char* local = std::getenv("ORBITINK_SIM_DICTIONARY_BASE_URL")) return local;
#endif
  return DICTIONARY_DOWNLOAD_BASE_URL;
}
constexpr size_t UNPACK_CHUNK = 16384;
constexpr size_t HASH_CHUNK = 4096;
}  // namespace

DictionaryDownloadActivity::DictionaryDownloadActivity(GfxRenderer& renderer, MappedInputManager& input,
                                                       const uint32_t payload)
    : Activity("DictionaryDownload", renderer, input), edition_(validBootPayload(payload) ? payload : FULL) {}

void DictionaryDownloadActivity::onEnter() {
  Activity::onEnter();
  mappedInput.setReaderTouchscreenOverride(true);
  auto wifi = makeUniqueNoThrow<WifiSelectionActivity>(renderer, mappedInput);
  if (!wifi) {
    LOG_ERR("DICTDL", "OOM: Wi-Fi selection");
    showResult(StrId::STR_MEMORY_ERROR, false);
    return;
  }
  WiFi.mode(WIFI_STA);
  startActivityForResult(std::move(wifi), [this](const ActivityResult& result) {
    pending_ = result.isCancelled ? Pending::Exit : Pending::Install;
  });
}

void DictionaryDownloadActivity::onExit() {
  popup_.clear();
  WiFi.disconnect(false);
  WiFi.mode(WIFI_OFF);
#ifdef SIMULATOR
  sdFontSystem.begin(renderer);
#endif
  mappedInput.setReaderTouchscreenOverride(false);
  Activity::onExit();
#ifndef SIMULATOR
  // Leave the minimal network boot and restore the normal reader resources.
  silentRestart();
#endif
}

bool DictionaryDownloadActivity::pollCancel() {
  if (cancelled_) return true;
  mappedInput.update();
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) || mappedInput.wasHomeGesture() ||
      TouchHeaderBackButton::wasTapped(mappedInput, renderer)) {
    cancelled_ = true;
  }
  RenderLock lock(*this);
  popup_.handleInput(mappedInput, [this] { requestUpdate(); });
  return cancelled_;
}

void DictionaryDownloadActivity::showBusy(const StrId phase) {
  {
    RenderLock lock(*this);
    busy_ = true;
    phase_ = phase;
    progress_[0] = '\0';
    lastProgressAt_ = 0;
    const StrId options[] = {StrId::STR_CANCEL};
    popup_.show(
        StrId::STR_DICTIONARY, options, 1, 0, [this](int) { cancelled_ = true; },
        OptionPopup::Note(I18N.get(phase_), progress_));
    popup_.setCancelCallback([this] { cancelled_ = true; });
  }
  requestUpdateAndWait();
}

void DictionaryDownloadActivity::progress(const size_t done, const size_t total) {
  const uint32_t now = millis();
  if (lastProgressAt_ && now - lastProgressAt_ < ProgressFramePacer::DEFAULT_INTERVAL_MS && done != total) return;
  lastProgressAt_ = now;
  {
    RenderLock lock(*this);
    char doneText[16];
    char totalText[16];
    StringUtils::formatByteSize(done, doneText, sizeof(doneText));
    StringUtils::formatByteSize(total, totalText, sizeof(totalText));
    const unsigned percent = total ? static_cast<unsigned>(static_cast<uint64_t>(done) * 100 / total) : 0;
    std::snprintf(progress_, sizeof(progress_), "%u\xC2\xA0%%  %s / %s", percent, doneText, totalText);
  }
  requestUpdate(true);
}

void DictionaryDownloadActivity::showResult(const StrId message, const bool retry) {
  RenderLock lock(*this);
  busy_ = false;
  const StrId options[] = {retry ? StrId::STR_CANCEL : StrId::STR_OK, StrId::STR_RETRY};
  popup_.show(
      StrId::STR_DICTIONARY, options, retry ? 2 : 1, -1,
      [this](const int index) { pending_ = index == 1 ? Pending::Install : Pending::Exit; },
      OptionPopup::Note(EDITIONS[edition_].name, I18N.get(message)));
  popup_.setCancelCallback([this] { pending_ = Pending::Exit; });
  requestUpdate();
}

bool DictionaryDownloadActivity::matchesDigest(const std::string& path, void* context) {
  auto& self = *static_cast<DictionaryDownloadActivity*>(context);
  const Edition& edition = EDITIONS[self.edition_];
  self.showBusy(StrId::STR_ASSET_VERIFYING);
  auto buffer = makeUniqueNoThrow<uint8_t[]>(HASH_CHUNK);
  HalFile file;
  if (!buffer || !Storage.openFileForRead("DICTDL", path, file)) return false;
  mbedtls_sha256_context hash;
  mbedtls_sha256_init(&hash);
  bool ok = mbedtls_sha256_starts(&hash, 0) == 0;
  size_t done = 0;
  while (ok && done < edition.bytes && !self.pollCancel()) {
    const int count = file.read(buffer.get(), HASH_CHUNK);
    if (count <= 0) break;
    ok = mbedtls_sha256_update(&hash, buffer.get(), count) == 0;
    done += static_cast<size_t>(count);
    self.progress(done, edition.bytes);
    delay(1);
  }
  uint8_t digest[32] = {};
  ok = ok && done == edition.bytes && mbedtls_sha256_finish(&hash, digest) == 0;
  mbedtls_sha256_free(&hash);
  file.close();
  char hex[65] = {};
  for (size_t i = 0; i < sizeof(digest); ++i) std::snprintf(hex + 2 * i, 3, "%02x", digest[i]);
  return ok && std::strcmp(hex, edition.sha256) == 0;
}

StrId DictionaryDownloadActivity::download(const std::string& archive) {
  const Edition& edition = EDITIONS[edition_];
  showBusy(StrId::STR_DOWNLOADING);
  HttpDownloader::DownloadOptions options;
  options.shouldCancel = [this] { return pollCancel(); };
  // The file never changes under its address: a transfer that a power cut stopped resumes.
  options.preservePartial = true;
  options.resumePartial = true;
  options.checkFreeSpace = true;
  options.expectedBytes = edition.bytes;
  options.maxBytes = edition.bytes;
  options.transport = AssetDownloadService::transport();
  options.reserveFullRecord = true;
  options.validateWithContext = matchesDigest;
  options.validationContext = this;
  const auto result = HttpDownloader::downloadToFile(
      baseUrl() + edition.name + ".zip", archive,
      [this](const size_t done, const size_t total) { progress(done, total); }, nullptr, "", "", options);
  if (result == HttpDownloader::OK) return StrId::STR_OK;
  LOG_ERR("DICTDL", "%s: download error %d", edition.name, static_cast<int>(result));
  return result == HttpDownloader::INSUFFICIENT_SPACE ? StrId::STR_SD_CARD_FULL : StrId::STR_DOWNLOAD_FAILED;
}

StrId DictionaryDownloadActivity::unpack(const std::string& archive, const std::string& root) {
  const std::string name = EDITIONS[edition_].name;
  // A hidden folder is never listed as a dictionary: a power cut here leaves nothing half usable.
  const std::string staging = root + "/." + name;
  const std::string target = root + "/" + name;
  showBusy(StrId::STR_ASSET_INSTALLING);
  if (Storage.exists(staging.c_str()) && !Storage.removeDir(staging.c_str())) return StrId::STR_LANGUAGE_IO_ERROR;
  if (!Storage.mkdir(staging.c_str())) return StrId::STR_LANGUAGE_IO_ERROR;
  for (const char* extension : FILES) {
    const std::string entry = name + extension;
    size_t total = 0;
    ZipFileStreamReader reader;
    HalFile out;
    if (!ZipFile(archive).getInflatedFileSize((name + "/" + entry).c_str(), &total) ||
        !reader.begin(archive, (name + "/" + entry).c_str(), UNPACK_CHUNK) ||
        !Storage.openFileForWrite("DICTDL", staging + "/" + entry, out)) {
      LOG_ERR("DICTDL", "Cannot unpack %s", entry.c_str());
      return StrId::STR_LANGUAGE_IO_ERROR;
    }
    auto status = ZipStreamStatus::More;
    while (status == ZipStreamStatus::More && !pollCancel()) {
      status = reader.pump(out, UNPACK_CHUNK);
      progress(reader.produced(), total);
      delay(1);
    }
    const bool closed = out.close();
    if (cancelled_) return StrId::STR_CANCEL;
    if (status != ZipStreamStatus::Done || reader.produced() != total || !closed) {
      LOG_ERR("DICTDL", "Unpacking %s stopped at %zu of %zu bytes", entry.c_str(), reader.produced(), total);
      return StrId::STR_LANGUAGE_IO_ERROR;
    }
  }
  if (Storage.exists(target.c_str()) && !Storage.removeDir(target.c_str())) return StrId::STR_LANGUAGE_IO_ERROR;
  if (!Storage.rename(staging.c_str(), target.c_str())) return StrId::STR_LANGUAGE_IO_ERROR;
  Dictionary::saveGlobalDictPath((target + "/" + name).c_str());
  return StrId::STR_OK;
}

void DictionaryDownloadActivity::install() {
  cancelled_ = false;
  dictionaryRegistry.discover();
  std::string root = dictionaryRegistry.root();
  dictionaryRegistry.clear();
  if (root.empty()) root = "/dictionaries";
  const std::string archive = root + "/." + EDITIONS[edition_].name + ".zip";
  StrId result = StrId::STR_LANGUAGE_IO_ERROR;
  if (Storage.exists(root.c_str()) || Storage.mkdir(root.c_str())) {
    result = download(archive);
    if (result == StrId::STR_OK && !cancelled_) result = unpack(archive, root);
  }
  busy_ = false;
  if (result == StrId::STR_OK || cancelled_) {
    if (Storage.exists(archive.c_str())) Storage.remove(archive.c_str());
    const std::string staging = root + "/." + EDITIONS[edition_].name;
    if (cancelled_ && Storage.exists(staging.c_str())) Storage.removeDir(staging.c_str());
  }
  if (cancelled_) {
    pending_ = Pending::Exit;
    return;
  }
  showResult(result == StrId::STR_OK ? StrId::STR_INSTALLED : result, result != StrId::STR_OK);
}

void DictionaryDownloadActivity::loop() {
  const auto pending = pending_;
  pending_ = Pending::None;
  if (pending == Pending::Install) {
    install();
    return;
  }
  if (pending == Pending::Exit) {
    onGoHome();
    return;
  }
  RenderLock lock(*this);
  popup_.handleInput(mappedInput, [this] { requestUpdate(); });
}

void DictionaryDownloadActivity::render(RenderLock&&) {
  renderer.clearScreen();
  TouchHeaderBackButton::drawCompact(renderer, tr(STR_DICTIONARY));
  if (popup_.isActive()) popup_.processTaskRender(renderer, mappedInput, refresh_, busy_);
}
