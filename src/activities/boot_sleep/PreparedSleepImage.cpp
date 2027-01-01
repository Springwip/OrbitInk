#include "PreparedSleepImage.h"

#include <BitmapHelpers.h>
#include <BmpToBmpConverter.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <JpegToBmpConverter.h>
#include <Logging.h>
#include <PngToBmpConverter.h>
#include <StoragePaths.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <vector>

#include "CrossPointSettings.h"

namespace {

// FAT timestamps can stay unchanged on no-RTC devices, including same-sized
// replacements. Read sequentially into a bounded stack chunk so cache identity
// reflects the actual content without retaining another image in RAM.
// A PNG or JPEG can be a photo of several megabytes: its size and both ends are enough there,
// because any change to a compressed picture moves the bytes that follow it.
bool sleepImageFingerprint(FsFile& file, const bool compressed, uint64_t& hash) {
  constexpr size_t COMPRESSED_END = 64 * 1024;
  if (!file.seek(0)) {
    LOG_ERR("SLP", "Failed to rewind sleep image for fingerprint");
    return false;
  }
  hash = 14695981039346656037ULL;
  uint8_t chunk[256];
  size_t remaining = file.size();
  const bool endsOnly = compressed && remaining > 2 * COMPRESSED_END;
  if (endsOnly) {
    hash ^= remaining;
    hash *= 1099511628211ULL;
  }
  size_t sinceYield = 0;
  while (remaining > 0) {
    const size_t count = std::min(remaining, sizeof(chunk));
    if (file.read(chunk, count) != static_cast<int>(count)) {
      LOG_ERR("SLP", "Failed to read sleep image for fingerprint");
      return false;
    }
    for (size_t i = 0; i < count; ++i) {
      hash ^= chunk[i];
      hash *= 1099511628211ULL;
    }
    remaining -= count;
    if (endsOnly && remaining == file.size() - COMPRESSED_END) {
      remaining = COMPRESSED_END;
      if (!file.seek(file.size() - COMPRESSED_END)) {
        LOG_ERR("SLP", "Failed to seek in sleep image for fingerprint");
        return false;
      }
    }
    sinceYield += count;
    if (sinceYield >= 65536) {
      vTaskDelay(1);
      sinceYield = 0;
    }
  }
  // The converter parses from the start; do not leave callers at EOF.
  if (file.seek(0)) return true;
  LOG_ERR("SLP", "Failed to rewind fingerprinted sleep image");
  return false;
}

// Every image, sizing mode and tone keeps its prepared copy, about 200 KB each. Past this many they
// are all dropped, and the ones still in use are prepared again when their turn comes.
constexpr int MAX_PREPARED_SLEEP_IMAGES = 64;

bool isPreparedSleepImage(const char* name) {
  const size_t length = strlen(name);
  return strncmp(name, "sleep_", 6) == 0 && length > 10 && strcmp(name + length - 4, ".bmp") == 0 &&
         strspn(name + 6, "0123456789") == length - 10;
}

void trimPreparedSleepImages() {
  std::vector<std::string> prepared;
  HalFile folder = Storage.open(ORBITINK_DATA_DIR);
  if (!folder || !folder.isDirectory()) return;
  for (HalFile entry = folder.openNextFile(); entry; entry = folder.openNextFile()) {
    char name[64] = {};
    entry.getName(name, sizeof(name));
    if (!entry.isDirectory() && isPreparedSleepImage(name)) prepared.emplace_back(name);
  }
  folder.close();
  if (prepared.size() < MAX_PREPARED_SLEEP_IMAGES) return;
  for (const std::string& name : prepared) Storage.remove((ORBITINK_DATA_DIR "/" + name).c_str());
  LOG_INF("SLP", "Dropped %u prepared sleep images", static_cast<unsigned>(prepared.size()));
}

using Converter = bool (*)(FsFile&, Print&, int, int, bool, ImageToneProfile);

Converter converterFor(const std::string& path) {
  if (FsHelpers::hasBmpExtension(path)) return BmpToBmpConverter::bmpFileToBmpStream;
  return FsHelpers::hasPngExtension(path) ? PngToBmpConverter::pngFileToPictureBmp
                                          : JpegToBmpConverter::jpegFileToPictureBmp;
}

}  // namespace

namespace PreparedSleepImage {

bool isSupported(const std::string& path) {
  return FsHelpers::hasBmpExtension(path) || FsHelpers::hasPngExtension(path) || FsHelpers::hasJpgExtension(path);
}

bool pinNeedsCustomScreen(const std::string& path) {
  // Pinning a BMP has never changed the setting.
  if (FsHelpers::hasBmpExtension(path)) return false;
  switch (SETTINGS.sleepScreen) {
    case CrossPointSettings::SLEEP_SCREEN_MODE::CUSTOM:
    case CrossPointSettings::SLEEP_SCREEN_MODE::COVER_CUSTOM:
    case CrossPointSettings::SLEEP_SCREEN_MODE::AGENDA_SLEEP:
      return false;
    case CrossPointSettings::SLEEP_SCREEN_MODE::OVERLAY:
    case CrossPointSettings::SLEEP_SCREEN_MODE::COVER_OVERLAY:
      return !FsHelpers::hasPngExtension(path);
    default:
      return true;
  }
}

std::string prepare(const GfxRenderer& renderer, const std::string& path, const int width, const int height,
                    const bool crop, const ImageToneProfile toneProfile) {
  FsFile file;
  if (!isSupported(path) || !Storage.openFileForRead("SLP", path, file)) {
    LOG_ERR("SLP", "Failed to open sleep image: %s", path.c_str());
    return {};
  }
  uint64_t fingerprint = 0;
  if (!sleepImageFingerprint(file, !FsHelpers::hasBmpExtension(path), fingerprint)) {
    file.close();
    return {};
  }
  // Rebuild when the image, its bounds, sizing mode or tone mapping changes.
  const std::string key = path + '|' + std::to_string(fingerprint) + '|' + std::to_string(width) + 'x' +
                          std::to_string(height) + (crop ? "|c" : "|f") + coverToneSuffix(toneProfile) +
                          panelGrayLevelsTag(toneProfile) + "|v2";
  const std::string cachePath = ORBITINK_DATA_DIR "/sleep_" + std::to_string(std::hash<std::string>{}(key)) + ".bmp";
  bool ok = true;
  if (!Storage.exists(cachePath.c_str())) {
    trimPreparedSleepImages();
    const std::string tmpPath = cachePath + ".tmp";
    // The PNG and JPEG decoders need tens of KB in one piece, and the reader font can be loaded again.
    if (!FsHelpers::hasBmpExtension(path)) renderer.releaseSdCardFontForLowMemory(SETTINGS.getReaderFontId());
    FsFile out;
    [[maybe_unused]] const uint32_t started = millis();
    ok = Storage.openFileForWrite("SLP", tmpPath, out) &&
         converterFor(path)(file, out, width, height, crop, toneProfile);
    if (out.isOpen()) ok = out.close() && ok;
    if (ok) ok = Storage.rename(tmpPath.c_str(), cachePath.c_str());
    if (ok) {
      LOG_INF("SLP", "Prepared sleep image in %u ms: %s", static_cast<unsigned>(millis() - started), path.c_str());
    } else {
      LOG_ERR("SLP", "Failed to convert sleep image: %s", path.c_str());
      Storage.remove(tmpPath.c_str());
    }
  }
  file.close();  // SdFat permits only one reader per path
  return ok ? cachePath : std::string{};
}

}  // namespace PreparedSleepImage
