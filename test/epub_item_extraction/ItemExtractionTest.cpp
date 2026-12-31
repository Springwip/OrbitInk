// Runs the production Epub::extractItemToFile() on a card that fails.
#include <HalStorage.h>

#include <cassert>
#include <string>

#define LOG_DBG(...) ((void)0)
#define LOG_ERR(...) ((void)0)
static uint32_t millis() { return 0; }

struct Epub {
  std::string content = "picture bytes";
  bool readItemContentsToStream(const std::string&, FsFile& out, size_t) const {
    return out.write(content.data(), content.size()) == content.size();
  }
  bool extractItemToFile(const std::string& itemHref, const std::string& destPath, size_t chunkSize) const;
};

#include "ItemExtraction.inc"

static std::string shown(const char* path) {
  const auto* bytes = Storage.bytes(path);
  return bytes ? std::string(bytes->begin(), bytes->end()) : "(missing)";
}

int main() {
  const char* path = "/cache/img_0_0.jpg";
  const Epub book;
  assert(book.extractItemToFile("a.jpg", path, 256) && shown(path) == book.content);
  assert(!Storage.exists("/cache/img_0_0.jpg.tmp"));

  // Power lost at any step: the picture is whole or it is not there, never cut.
  for (long steps = 0; steps < 6; ++steps) {
    Storage.reset();
    Storage.faults().powerCutAfter = steps;
    const bool done = book.extractItemToFile("a.jpg", path, 256);
    assert(shown(path) == (done ? book.content : "(missing)"));
  }

  // A full card, and a last sector the card refuses at close.
  Storage.reset();
  Storage.faults().cardFreeBytes = 5;
  assert(!book.extractItemToFile("a.jpg", path, 256) && !Storage.exists(path));
  Storage.reset();
  Storage.faults().failClose = {path, "/cache/img_0_0.jpg.tmp"};
  assert(!book.extractItemToFile("a.jpg", path, 256) && !Storage.exists(path));
  assert(!Storage.exists("/cache/img_0_0.jpg.tmp"));
}
