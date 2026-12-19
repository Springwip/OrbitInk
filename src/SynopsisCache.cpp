#include "SynopsisCache.h"

#include <BookOrbitCredentialStore.h>
#include <HalStorage.h>
#include <Logging.h>
#include <StoragePaths.h>
#include <uzlib.h>

#include <cstring>

#include "util/SynopsisText.h"

namespace SynopsisCache {
namespace {

constexpr char PATH[] = ORBITINK_DATA_DIR "/bookorbit_synopses.bin";
// Header: magic "OSY1", u32 CRC32 of the server URL, u32 use counter. Each slot: i64 book id,
// u32 last use (0 = empty), u16 text length, then the text padded to kMaxBytes.
constexpr char MAGIC[4] = {'O', 'S', 'Y', '1'};
constexpr size_t HEADER_SIZE = 12;
constexpr size_t SLOT_HEAD = 14;
constexpr size_t SLOT_SIZE = SLOT_HEAD + synopsis_text::kMaxBytes;
constexpr size_t FILE_SIZE = HEADER_SIZE + kSlots * SLOT_SIZE;

struct SlotHead {
  int64_t bookId = 0;
  uint32_t used = 0;
  uint16_t length = 0;
};

uint32_t serverCrc() {
  const std::string& url = BOOKORBIT_STORE.getServerUrl();
  return uzlib_crc32(url.data(), static_cast<unsigned int>(url.size()), 0);
}

size_t slotOffset(const uint32_t slot) { return HEADER_SIZE + static_cast<size_t>(slot) * SLOT_SIZE; }

bool readHead(HalFile& file, const uint32_t slot, SlotHead& head) {
  uint8_t bytes[SLOT_HEAD];
  if (!file.seek(slotOffset(slot)) || file.read(bytes, SLOT_HEAD) != static_cast<int>(SLOT_HEAD)) return false;
  memcpy(&head.bookId, bytes, 8);
  memcpy(&head.used, bytes + 8, 4);
  memcpy(&head.length, bytes + 12, 2);
  return head.length <= synopsis_text::kMaxBytes;
}

bool writeUsed(HalFile& file, const uint32_t slot, const uint32_t used) {
  return file.seek(slotOffset(slot) + 8) && file.write(&used, sizeof(used)) == sizeof(used);
}

// The counter in the header: the next stamp. Past UINT32_MAX uses the cache starts again.
bool nextUse(HalFile& file, uint32_t& use) {
  uint32_t counter = 0;
  if (!file.seek(8) || file.read(&counter, sizeof(counter)) != static_cast<int>(sizeof(counter))) return false;
  if (counter == UINT32_MAX) return false;
  use = counter + 1;
  return file.seek(8) && file.write(&use, sizeof(use)) == sizeof(use);
}

// The cache file for the configured server, opened read-write; false when there is none
// that fits (missing, another server, another format or size).
bool openValid(HalFile& file) {
  file = Storage.open(PATH, O_RDWR);
  if (!file) return false;
  uint8_t header[HEADER_SIZE];
  uint32_t crc = 0;
  const bool valid = file.fileSize() == FILE_SIZE && file.read(header, HEADER_SIZE) == static_cast<int>(HEADER_SIZE) &&
                     memcmp(header, MAGIC, sizeof(MAGIC)) == 0 && (memcpy(&crc, header + 4, 4), crc == serverCrc());
  if (!valid) file.close();
  return valid;
}

bool create(HalFile& file) {
  file = Storage.open(PATH, O_RDWR | O_CREAT | O_TRUNC);
  if (!file) {
    LOG_ERR("SYNO", "Cannot create %s", PATH);
    return false;
  }
  uint8_t header[HEADER_SIZE] = {};
  memcpy(header, MAGIC, sizeof(MAGIC));
  const uint32_t crc = serverCrc();
  memcpy(header + 4, &crc, 4);
  if (file.write(header, HEADER_SIZE) != HEADER_SIZE) return false;
  // Empty slots: zero heads, the text area left to the file's growth on first write.
  const uint8_t empty[SLOT_HEAD] = {};
  for (uint32_t slot = 0; slot < kSlots; slot++) {
    if (!file.seek(slotOffset(slot)) || file.write(empty, SLOT_HEAD) != SLOT_HEAD) return false;
  }
  // The full size up front, so a valid file always has every slot.
  const uint8_t zero = 0;
  return file.seek(FILE_SIZE - 1) && file.write(&zero, 1) == 1;
}
}  // namespace

bool get(const int64_t bookId, std::string& outText) {
  outText.clear();
  if (bookId <= 0) return false;
  HalFile file;
  if (!openValid(file)) return false;
  bool found = false;
  SlotHead head;
  for (uint32_t slot = 0; slot < kSlots && !found; slot++) {
    if (!readHead(file, slot, head) || head.used == 0 || head.bookId != bookId) continue;
    found = true;
    outText.resize(head.length);
    if (head.length > 0 && file.read(&outText[0], head.length) != static_cast<int>(head.length)) {
      outText.clear();
      found = false;
      break;
    }
    uint32_t use = 0;
    if (nextUse(file, use)) writeUsed(file, slot, use);
  }
  file.close();
  return found && !outText.empty();
}

bool put(const int64_t bookId, const std::string& text) {
  if (bookId <= 0 || text.empty()) return false;
  // Callers pass synopsis_text::plain() output; a longer text is cut the same way.
  const std::string bounded = text.size() > synopsis_text::kMaxBytes ? synopsis_text::plain(text) : text;
  HalFile file;
  if (!openValid(file)) {
    if (file) file.close();
    if (!create(file)) {
      if (file) file.close();
      Storage.remove(PATH);
      return false;
    }
  }
  // Its own slot, else an empty one, else the least recently used.
  uint32_t chosen = kSlots;
  uint32_t empty = kSlots;
  uint32_t oldest = 0;
  uint32_t oldestUse = UINT32_MAX;
  SlotHead head;
  for (uint32_t slot = 0; slot < kSlots; slot++) {
    if (!readHead(file, slot, head)) continue;
    if (head.used != 0 && head.bookId == bookId) {
      chosen = slot;
      break;
    }
    if (head.used == 0) {
      if (empty == kSlots) empty = slot;
    } else if (head.used < oldestUse) {
      oldestUse = head.used;
      oldest = slot;
    }
  }
  if (chosen == kSlots) chosen = empty != kSlots ? empty : oldest;
  uint32_t use = 0;
  bool ok = nextUse(file, use);
  if (!ok) {
    // The counter ran out: start again rather than stamp every slot the same.
    file.close();
    Storage.remove(PATH);
    return put(bookId, bounded);
  }
  const auto length = static_cast<uint16_t>(bounded.size());
  uint8_t bytes[SLOT_HEAD];
  memcpy(bytes, &bookId, 8);
  memcpy(bytes + 8, &use, 4);
  memcpy(bytes + 12, &length, 2);
  // The slot emptied first, then the text, then the head that makes it count: a write that
  // fails part way leaves an empty slot, never a book's head over another book's text.
  ok = writeUsed(file, chosen, 0) && file.seek(slotOffset(chosen) + SLOT_HEAD) &&
       file.write(bounded.data(), length) == length && file.seek(slotOffset(chosen)) &&
       file.write(bytes, SLOT_HEAD) == SLOT_HEAD;
  if (!ok) LOG_ERR("SYNO", "Cannot write the synopsis of book %lld", static_cast<long long>(bookId));
  file.close();
  return ok;
}
}  // namespace SynopsisCache
