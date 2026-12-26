#include "DictionaryDownloadActivity.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <WiFi.h>
#include <ZipFile.h>
#include <mbedtls/sha256.h>

#include <cstdio>
#include <cstdlib>

#include "MappedInputManager.h"
#include "SdCardFontSystem.h"
#include "SilentRestart.h"
#include "activities/network/WifiSelectionActivity.h"
#include "components/MenuPage.h"
#include "components/TouchHeaderBackButton.h"
#include "network/AssetDownloadTransport.h"
#include "network/HttpDownloader.h"
#include "util/Dictionary.h"
#include "util/DictionaryRegistry.h"
#include "util/ProgressFramePacer.h"
#include "util/StringUtils.h"

#ifndef DICTIONARY_DOWNLOAD_BASE_URL
#define DICTIONARY_DOWNLOAD_BASE_URL "https://springwip.github.io/OrbitInk-Assets/dictionaries/"
#endif

namespace {
using DictionaryCatalog::Edition;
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

// Kept beside an installed dictionary: the digest of its archive, which tells a replaced one apart.
std::string digestPath(const std::string& root, const std::string& name) {
  return root + "/" + name + "/" + name + ".sha256";
}
}  // namespace

DictionaryDownloadActivity::DictionaryDownloadActivity(GfxRenderer& renderer, MappedInputManager& input)
    : Activity("DictionaryDownload", renderer, input) {}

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
    pending_ = result.isCancelled ? Pending::Exit : Pending::List;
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
  // Without a list, what failed is the list itself.
  const Pending again = editions_.empty() ? Pending::List : Pending::Install;
  popup_.show(
      StrId::STR_DICTIONARY, options, retry ? 2 : 1, -1,
      [this, again](const int index) { pending_ = index == 1 ? again : Pending::Exit; },
      OptionPopup::Note(editions_.empty() ? tr(STR_DOWNLOAD_DICTIONARY) : editions_[edition_].label.c_str(),
                        I18N.get(message)));
  popup_.setCancelCallback([this] { pending_ = Pending::Exit; });
  requestUpdate();
}

std::string DictionaryDownloadActivity::findRoot() {
  dictionaryRegistry.discover();
  std::string root = dictionaryRegistry.root();
  dictionaryRegistry.clear();
  return root.empty() ? "/dictionaries" : root;
}

void DictionaryDownloadActivity::loadList() {
  cancelled_ = false;
  editions_.clear();
  showBusy(StrId::STR_LOADING);
  HttpDownloader::DownloadOptions options;
  options.shouldCancel = [this] { return pollCancel(); };
  options.maxBytes = DictionaryCatalog::MAX_BYTES;
  options.transport = AssetDownloadService::transport();
  std::string json;
  const auto result = HttpDownloader::streamUrl(
      baseUrl() + "dictionaries.json",
      [&json](const uint8_t* data, const size_t size) {
        json.append(reinterpret_cast<const char*>(data), size);
        return true;
      },
      nullptr, "", "", options);
  busy_ = false;
  if (cancelled_) {
    pending_ = Pending::Exit;
    return;
  }
  if (result != HttpDownloader::OK || !DictionaryCatalog::parse(json, editions_)) {
    LOG_ERR("DICTDL", "Dictionary list: download result %d, %zu bytes", static_cast<int>(result), json.size());
    showResult(StrId::STR_DOWNLOAD_FAILED, true);
    return;
  }
  showList();
}

void DictionaryDownloadActivity::showList() {
  const std::string root = findRoot();
  RenderLock lock(*this);
  const bool page = MenuPage::applies(renderer);
  std::vector<std::string> labels;
  std::vector<std::string> values;
  labels.reserve(editions_.size());
  values.reserve(editions_.size());
  for (const Edition& edition : editions_) {
    char text[65];
    StringUtils::formatByteSize(edition.bytes, text, sizeof(text));
    if (Storage.exists((root + "/" + edition.name + "/" + edition.name + ".idx").c_str())) {
      // Without a digest, the dictionary was installed by an older version or copied by hand.
      const std::string digest = digestPath(root, edition.name);
      const bool replaced = Storage.exists(digest.c_str()) &&
                            Storage.readFileToBuffer(digest.c_str(), text, sizeof(text)) > 0 && edition.sha256 != text;
      values.emplace_back(replaced ? tr(STR_UPDATE) : tr(STR_INSTALLED));
    } else {
      values.emplace_back(text);
    }
    labels.push_back(edition.label);
    if (!page) labels.back() += " (" + values.back() + ")";
  }
  popup_.show(StrId::STR_DOWNLOAD_DICTIONARY, labels, OptionPopup::startAt(0), [this](const int index) {
    edition_ = static_cast<size_t>(index);
    pending_ = Pending::Install;
  });
  popup_.setRowValues(std::move(values));
  popup_.hideFocusWhenTouchOpened();
  popup_.setCancelCallback([this] { pending_ = Pending::Exit; });
  requestUpdate();
}

bool DictionaryDownloadActivity::matchesDigest(const std::string& path, void* context) {
  auto& self = *static_cast<DictionaryDownloadActivity*>(context);
  const Edition& edition = self.editions_[self.edition_];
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
  return ok && edition.sha256 == hex;
}

StrId DictionaryDownloadActivity::download(const std::string& archive) {
  const Edition& edition = editions_[edition_];
  showBusy(StrId::STR_DOWNLOADING);
  HttpDownloader::DownloadOptions options;
  options.shouldCancel = [this] { return pollCancel(); };
  // A transfer that a power cut stopped resumes. If the file was replaced since, the digest refuses
  // the mix and removes it, and Retry starts over.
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
  LOG_ERR("DICTDL", "%s: download error %d", edition.name.c_str(), static_cast<int>(result));
  return result == HttpDownloader::INSUFFICIENT_SPACE ? StrId::STR_SD_CARD_FULL : StrId::STR_DOWNLOAD_FAILED;
}

StrId DictionaryDownloadActivity::unpack(const std::string& archive, const std::string& root) {
  const std::string& name = editions_[edition_].name;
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
  // Only used to offer an update: the dictionary is complete without it.
  if (!Storage.writeFile((staging + "/" + name + ".sha256").c_str(), editions_[edition_].sha256.c_str())) {
    LOG_ERR("DICTDL", "Cannot keep the digest of %s", name.c_str());
  }
  if (Storage.exists(target.c_str()) && !Storage.removeDir(target.c_str())) return StrId::STR_LANGUAGE_IO_ERROR;
  if (!Storage.rename(staging.c_str(), target.c_str())) return StrId::STR_LANGUAGE_IO_ERROR;
  Dictionary::saveGlobalDictPath((target + "/" + name).c_str());
  return StrId::STR_OK;
}

void DictionaryDownloadActivity::install() {
  cancelled_ = false;
  const std::string root = findRoot();
  const std::string archive = root + "/." + editions_[edition_].name + ".zip";
  StrId result = StrId::STR_LANGUAGE_IO_ERROR;
  if (Storage.exists(root.c_str()) || Storage.mkdir(root.c_str())) {
    result = download(archive);
    if (result == StrId::STR_OK && !cancelled_) result = unpack(archive, root);
  }
  busy_ = false;
  if (result == StrId::STR_OK || cancelled_) {
    if (Storage.exists(archive.c_str())) Storage.remove(archive.c_str());
    const std::string staging = root + "/." + editions_[edition_].name;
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
  if (pending == Pending::List) {
    loadList();
    return;
  }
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
