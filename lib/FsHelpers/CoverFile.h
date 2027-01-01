#pragma once

#include <HalStorage.h>
#include <Logging.h>
#include <Print.h>

#include <cstddef>
#include <cstdint>
#include <string>

// A converted picture, written beside its name and renamed once whole and closed: a reset
// or a full card leaves no half picture that would pass for the cover from then on.
namespace CoverFile {

// The converters write their headers a byte at a time without looking at the result.
class CheckedOutput final : public Print {
 public:
  explicit CheckedOutput(HalFile& file) : file(file) {}
  size_t write(const uint8_t value) override { return write(&value, 1); }
  size_t write(const uint8_t* data, const size_t length) override {
    const size_t written = failed ? 0 : file.write(data, length);
    failed = failed || written != length;
    return written;
  }
  bool ok() const { return !failed; }

 private:
  HalFile& file;
  bool failed = false;
};

// convert(Print&) says whether the picture is complete.
template <typename Convert>
bool write(const char* tag, const std::string& path, Convert&& convert) {
  const std::string part = path + ".tmp";
  HalFile file;
  if (!Storage.openFileForWrite(tag, part, file)) {
    LOG_ERR(tag, "Could not create %s", part.c_str());
    return false;
  }
  CheckedOutput output(file);
  const bool converted = convert(output);
  const bool closed = file.close();
  const bool whole = converted && output.ok() && closed;
  // SdFat does not rename over a file: one rejected by the caller is dropped only now.
  if (whole && (!Storage.exists(path.c_str()) || Storage.remove(path.c_str())) &&
      Storage.rename(part.c_str(), path.c_str())) {
    return true;
  }
  if (converted) LOG_ERR(tag, "Could not write %s", path.c_str());
  Storage.remove(part.c_str());
  return false;
}
}  // namespace CoverFile
