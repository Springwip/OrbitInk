#pragma once

#include <HalStorage.h>
#include <OwnedFileSwap.h>

#include <array>
#include <cstdint>
#include <string>

// Which copy of a book its reader cache was made from: the size and FAT date of the file, kept
// in <cache>/source.bin. A book replaced under the same name on a computer, or in USB Drive
// mode, tells the firmware nothing; without this its old chapters stayed on screen until a
// Library scan. A replacement that keeps both needs "Clear cache", as for CssCacheSource.
namespace BookSourceIdentity {
using Identity = std::array<uint32_t, 4>;  // magic, size (two halves), FAT date and time
constexpr uint32_t MAGIC = 0x4B534F31;     // "1OSK"

enum class State : uint8_t { Same, Changed, Unknown };  // Unknown: no usable record

inline std::string recordPath(const std::string& cachePath) { return cachePath + "/source.bin"; }

inline bool read(const std::string& bookPath, Identity& identity) {
  HalFile file;
  if (!Storage.openFileForRead("BSI", bookPath, file)) return false;
  const uint64_t size = file.size();
  const uint32_t modified = file.modificationTime();
  file.close();
  if (size == 0) return false;
  identity = {MAGIC, static_cast<uint32_t>(size), static_cast<uint32_t>(size >> 32), modified};
  return true;
}

inline State compare(const std::string& cachePath, const Identity& identity) {
  HalFile file = Storage.open(recordPath(cachePath).c_str());
  if (!file) return State::Unknown;
  Identity stored{};
  const bool valid =
      file.size() == sizeof(stored) && file.read(stored.data(), sizeof(stored)) == static_cast<int>(sizeof(stored));
  file.close();
  if (!valid || stored[0] != MAGIC) return State::Unknown;
  return stored == identity ? State::Same : State::Changed;
}

inline bool save(const std::string& cachePath, const Identity& identity) {
  return OwnedFileSwap::save("BSI", recordPath(cachePath), reinterpret_cast<const uint8_t*>(identity.data()),
                             sizeof(identity));
}
}  // namespace BookSourceIdentity
