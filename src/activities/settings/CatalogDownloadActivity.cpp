#include "CatalogDownloadActivity.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <WiFi.h>
#include <mbedtls/sha256.h>

#include <cstdio>
#include <cstdlib>

#include "MappedInputManager.h"
#include "SdCardFontSystem.h"
#include "SilentRestart.h"
#include "activities/network/WifiSelectionActivity.h"
#include "components/DownloadPage.h"
#include "components/MenuPage.h"
#include "components/TouchHeaderBackButton.h"
#include "network/AssetDownloadTransport.h"
#include "network/HttpDownloader.h"
#include "util/ProgressFramePacer.h"

namespace {
using DownloadCatalog::Edition;
constexpr size_t HASH_CHUNK = 4096;
}  // namespace

CatalogDownloadActivity::CatalogDownloadActivity(const char* name, GfxRenderer& renderer, MappedInputManager& input,
                                                 const Source& source)
    : Activity(name, renderer, input), source_(source) {}

std::string CatalogDownloadActivity::baseUrl() const {
#ifdef SIMULATOR
  if (const char* local = std::getenv(source_.simulatorUrl)) return local;
#endif
  return source_.baseUrl;
}

void CatalogDownloadActivity::onEnter() {
  Activity::onEnter();
  mappedInput.setReaderTouchscreenOverride(true);
  auto wifi = makeUniqueNoThrow<WifiSelectionActivity>(renderer, mappedInput);
  if (!wifi) {
    LOG_ERR("CATDL", "OOM: Wi-Fi selection");
    showResult(StrId::STR_MEMORY_ERROR, false);
    return;
  }
  WiFi.mode(WIFI_STA);
  startActivityForResult(std::move(wifi), [this](const ActivityResult& result) {
    pending_ = result.isCancelled ? Pending::Exit : Pending::List;
  });
}

void CatalogDownloadActivity::onExit() {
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

bool CatalogDownloadActivity::pollCancel() {
  if (cancelled_) return true;
  mappedInput.update();
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) || mappedInput.wasHomeGesture() ||
      TouchHeaderBackButton::wasTapped(mappedInput, renderer)) {
    cancelled_ = true;
  }
  RenderLock lock(*this);
  if (popup_.isActive()) {
    popup_.handleInput(mappedInput, [this] { requestUpdate(); });
  } else if (DownloadPage::cancelTapped(mappedInput, renderer)) {
    cancelled_ = true;
  }
  return cancelled_;
}

void CatalogDownloadActivity::showBusy(const StrId phase) {
  {
    RenderLock lock(*this);
    busy_ = true;
    phase_ = phase;
    progress_[0] = '\0';
    done_ = total_ = 0;
    lastProgressAt_ = 0;
    page_ = MenuPage::applies(renderer);
    if (page_) {
      popup_.clear();
    } else {
      const StrId options[] = {StrId::STR_CANCEL};
      popup_.show(
          source_.title, options, 1, 0, [this](int) { cancelled_ = true; },
          OptionPopup::Note(I18N.get(phase_), progress_));
      popup_.setCancelCallback([this] { cancelled_ = true; });
    }
  }
  requestUpdateAndWait();
}

void CatalogDownloadActivity::progress(const size_t done, const size_t total) {
  const uint32_t now = millis();
  if (lastProgressAt_ && now - lastProgressAt_ < ProgressFramePacer::DEFAULT_INTERVAL_MS && done != total) return;
  lastProgressAt_ = now;
  {
    RenderLock lock(*this);
    done_ = done;
    total_ = total;
    char sizes[32];
    DownloadPage::sizesText(done, total, sizes, sizeof(sizes));
    const unsigned percent = total ? static_cast<unsigned>(static_cast<uint64_t>(done) * 100 / total) : 0;
    std::snprintf(progress_, sizeof(progress_), "%u\xC2\xA0%%  %s", percent, sizes);
  }
  requestUpdate(true);
}

void CatalogDownloadActivity::showResult(const StrId message, const bool retry) {
  RenderLock lock(*this);
  busy_ = false;
  const StrId options[] = {retry ? StrId::STR_CANCEL : StrId::STR_OK, StrId::STR_RETRY};
  // Without a list, what failed is the list itself.
  const Pending again = editions_.empty() ? Pending::List : Pending::Install;
  popup_.show(
      source_.title, options, retry ? 2 : 1, -1,
      [this, again](const int index) { pending_ = index == 1 ? again : Pending::Exit; },
      OptionPopup::Note(editions_.empty() ? I18N.get(source_.listTitle) : editions_[edition_].label.c_str(),
                        I18N.get(message)));
  popup_.setCancelCallback([this] { pending_ = Pending::Exit; });
  requestUpdate();
}

void CatalogDownloadActivity::loadList() {
  cancelled_ = false;
  editions_.clear();
  showBusy(StrId::STR_LOADING);
  HttpDownloader::DownloadOptions options;
  options.shouldCancel = [this] { return pollCancel(); };
  options.maxBytes = DownloadCatalog::MAX_BYTES;
  options.transport = AssetDownloadService::transport();
  std::string json;
  const auto result = HttpDownloader::streamUrl(
      baseUrl() + source_.list + ".json",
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
  if (result != HttpDownloader::OK || !DownloadCatalog::parse(json, source_.list, editions_)) {
    LOG_ERR("CATDL", "List of %s: download result %d, %zu bytes", source_.list, static_cast<int>(result), json.size());
    showResult(StrId::STR_DOWNLOAD_FAILED, true);
    return;
  }
  showList();
}

void CatalogDownloadActivity::showList() {
  const std::string root = folder();
  RenderLock lock(*this);
  const bool page = MenuPage::applies(renderer);
  std::vector<std::string> labels;
  std::vector<std::string> values;
  labels.reserve(editions_.size());
  values.reserve(editions_.size());
  for (const Edition& edition : editions_) {
    char text[16];
    DownloadPage::sizeText(edition.bytes, text, sizeof(text));
    switch (installed(root, edition)) {
      case Installed::No:
        values.emplace_back(text);
        break;
      case Installed::Older:
        values.emplace_back(tr(STR_UPDATE));
        break;
      case Installed::Yes:
        values.emplace_back(tr(STR_INSTALLED));
        break;
    }
    labels.push_back(edition.label);
    if (!page) labels.back() += " (" + values.back() + ")";
  }
  popup_.show(source_.listTitle, labels, OptionPopup::startAt(0), [this](const int index) {
    edition_ = static_cast<size_t>(index);
    pending_ = Pending::Install;
  });
  popup_.setRowValues(std::move(values));
  popup_.hideFocusWhenTouchOpened();
  popup_.setCancelCallback([this] { pending_ = Pending::Exit; });
  requestUpdate();
}

bool CatalogDownloadActivity::matchesDigest(const std::string& path, void* context) {
  auto& self = *static_cast<CatalogDownloadActivity*>(context);
  const Edition& edition = self.editions_[self.edition_];
  self.showBusy(StrId::STR_ASSET_VERIFYING);
  auto buffer = makeUniqueNoThrow<uint8_t[]>(HASH_CHUNK);
  HalFile file;
  if (!buffer || !Storage.openFileForRead("CATDL", path, file)) return false;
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

bool CatalogDownloadActivity::replacedSince(const std::string& digestPath, const Edition& edition) {
  char kept[65];
  return Storage.exists(digestPath.c_str()) && Storage.readFileToBuffer(digestPath.c_str(), kept, sizeof(kept)) > 0 &&
         edition.sha256 != kept;
}

StrId CatalogDownloadActivity::download(const std::string& archive) {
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
      baseUrl() + edition.name + source_.extension, archive,
      [this](const size_t done, const size_t total) { progress(done, total); }, nullptr, "", "", options);
  if (result == HttpDownloader::OK) return StrId::STR_OK;
  LOG_ERR("CATDL", "%s: download error %d", edition.name.c_str(), static_cast<int>(result));
  return result == HttpDownloader::INSUFFICIENT_SPACE ? StrId::STR_SD_CARD_FULL : StrId::STR_DOWNLOAD_FAILED;
}

void CatalogDownloadActivity::install() {
  cancelled_ = false;
  const std::string root = folder();
  const std::string archive = root + "/." + editions_[edition_].name + source_.extension;
  StrId result = StrId::STR_LANGUAGE_IO_ERROR;
  if (Storage.exists(root.c_str()) || Storage.mkdir(root.c_str())) {
    result = download(archive);
    if (result == StrId::STR_OK && !cancelled_) result = place(archive, root, editions_[edition_]);
  }
  busy_ = false;
  if (result == StrId::STR_OK || cancelled_) {
    if (Storage.exists(archive.c_str())) Storage.remove(archive.c_str());
    if (cancelled_) discard(root, editions_[edition_]);
  }
  if (cancelled_) {
    pending_ = Pending::Exit;
    return;
  }
  showResult(result == StrId::STR_OK ? StrId::STR_INSTALLED : result, result != StrId::STR_OK);
}

void CatalogDownloadActivity::loop() {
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

void CatalogDownloadActivity::render(RenderLock&&) {
  renderer.clearScreen();
  if (page_ && !popup_.isActive()) {
    char sizes[32] = "";
    if (total_) DownloadPage::sizesText(done_, total_, sizes, sizeof(sizes));
    DownloadPage::Content content;
    content.heading = I18N.get(source_.title);
    content.state = I18N.get(phase_ == StrId::STR_DOWNLOADING ? StrId::STR_CATALOG_DOWNLOADING : phase_);
    if (!editions_.empty()) content.name = editions_[edition_].label.c_str();
    content.done = done_;
    content.total = total_;
    content.detail = sizes;
    DownloadPage::draw(renderer, content);
    DownloadPage::presentTask(renderer, refresh_, busy_, busy_);
    return;
  }
  TouchHeaderBackButton::drawCompact(renderer, I18N.get(source_.title));
  if (popup_.isActive()) popup_.processTaskRender(renderer, mappedInput, refresh_, busy_);
}
