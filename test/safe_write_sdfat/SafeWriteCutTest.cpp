// The firmware's safe writes on the real SdFat (patched, built for the host) over a FAT32 or
// exFAT image held in memory, cut after every sector write (beta.3 n° 19, SDF-2). Driven by
// test/scripts/test_safe_write_sdfat.py, which formats the images and checks them with fsck.
//
// A "save" is what PersistableStoreBase::writeDocToFileAtomic does on the device, with the
// same code where it can be shared: atomic_file::recover, the temporary file opened with
// O_TRUNC (SDCardManager::openFileForWrite), atomic_file::publish, with removals through
// sdfat_safe::removeFile (HalStorage::remove). Two stores live side by side in /.orbitink,
// one with a stale temporary file an earlier interrupted save left, plus a file rewritten
// in place with O_TRUNC (BookOrbitServerInfo, BookOrbitSyncMarkerFile...).
//
//   SafeWriteCutTest populate IMAGE         version 1 of every file, a stale temporary
//   SafeWriteCutTest count IMAGE            sector writes of an uncut save (version 2)
//   SafeWriteCutTest cut IMAGE OUT N        the save with a power cut after N sector writes
//   SafeWriteCutTest boot IMAGE OUT         the next boot: recover, then write a large file
//                                           (it takes the free clusters), then save
//                                           version 3; checks that no file changed under
//                                           another one, prints the listing
//   SafeWriteCutTest list IMAGE             the listing (path, size, FNV-1a of content)
//   SafeWriteCutTest removedir IMAGE N WAY  PERF-1: sector reads to remove a folder of N
//                                           files (and a subfolder of N/10), WAY = plain
//                                           (SdFat remove, before SDF-2), perfile (removeFile
//                                           per file, 8f3b743) or tree (removeTree, now)
//   SafeWriteCutTest renamecut IMAGE OUT N  /c/a.bin renamed to /c/b.bin, cut after N writes
//   SafeWriteCutTest shared IMAGE           exit 0 when a.bin and b.bin share their chain
//   SafeWriteCutTest removetree IMAGE OUT   removeTree("/c"), then a large file
//   SafeWriteCutTest fullcard IMAGE         fills the card, checks that writes are refused and
//                                           that they work again once a file is removed
//
// Mutants, built by the script to prove the test sees the defects SDF-2 removes:
//   -DSAFE_WRITE_PLAIN_REMOVE=1  removals through SdFat remove() (clusters freed first)
//   (SdFat without patch 0010)   O_TRUNC frees the chain before writing the entry (FAT32)

#include <AtomicFile.h>
#include <FsLib/FsLib.h>
#include <SdFatSafeRemove.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

class RamCard : public FsBlockDeviceInterface {
 public:
  std::vector<uint8_t> bytes;
  long budget = -1;  // sector writes left; -1 = no cut
  long writes = 0;
  long reads = 0;

  bool load(const char* path) {
    FILE* file = fopen(path, "rb");
    if (!file) return false;
    fseek(file, 0, SEEK_END);
    bytes.resize(static_cast<size_t>(ftell(file)));
    fseek(file, 0, SEEK_SET);
    const bool ok = fread(bytes.data(), 1, bytes.size(), file) == bytes.size();
    fclose(file);
    return ok;
  }
  bool save(const char* path) const {
    FILE* file = fopen(path, "wb");
    if (!file) return false;
    const bool ok = fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
    return fclose(file) == 0 && ok;
  }

  bool isBusy() override { return false; }
  bool syncDevice() override { return budget != 0; }
  Sector_t sectorCount() override { return bytes.size() / 512; }
  bool readSector(Sector_t sector, uint8_t* dst) override {
    if (static_cast<size_t>(sector) >= bytes.size() / 512) return false;
    reads++;
    memcpy(dst, bytes.data() + static_cast<size_t>(sector) * 512, 512);
    return true;
  }
  bool readSectors(Sector_t sector, uint8_t* dst, size_t count) override {
    for (size_t i = 0; i < count; i++) {
      if (!readSector(sector + i, dst + i * 512)) return false;
    }
    return true;
  }
  bool writeSector(Sector_t sector, const uint8_t* src) override {
    if (budget == 0 || static_cast<size_t>(sector) >= bytes.size() / 512) return false;  // power is gone
    if (budget > 0) budget--;
    writes++;
    memcpy(bytes.data() + static_cast<size_t>(sector) * 512, src, 512);
    return true;
  }
  bool writeSectors(Sector_t sector, const uint8_t* src, size_t count) override {
    for (size_t i = 0; i < count; i++) {
      if (!writeSector(sector + i, src + i * 512)) return false;
    }
    return true;
  }
};

FsVolume* gVolume = nullptr;

bool removePath(const char* path) {
#if SAFE_WRITE_PLAIN_REMOVE
  return gVolume->remove(path);
#else
  return sdfat_safe::removeFile(*gVolume, path);
#endif
}

const atomic_file::Operations OPS{
    nullptr,
    [](void*, const char* path) { return gVolume->exists(path); },
    [](void*, const char* path) { return removePath(path); },
    [](void*, const char* from, const char* to) { return gVolume->rename(from, to); },
};

// Several clusters each (512-byte clusters on the test images), so a freed chain shows.
struct Store {
  const char* path;
  size_t size;
};
constexpr Store STORES[] = {{"/.orbitink/settings.json", 3000}, {"/.orbitink/state.json", 1700}};
constexpr Store IN_PLACE = {"/.orbitink/server.txt", 1300};
constexpr char FILLER[] = "/filler.bin";

std::string content(const char* path, int version, size_t size) {
  std::string text(size, '\0');
  uint32_t seed = static_cast<uint32_t>(version) * 2654435761u;
  for (const char* p = path; *p; ++p) seed = seed * 31 + static_cast<unsigned char>(*p);
  for (size_t i = 0; i < size; i++) {
    seed = seed * 1103515245u + 12345u;
    text[i] = static_cast<char>('a' + (seed >> 16) % 26);
  }
  return text;
}

uint32_t fnv(const std::string& text) {
  uint32_t hash = 2166136261u;
  for (const unsigned char c : text) hash = (hash ^ c) * 16777619u;
  return hash;
}

bool writeWhole(const char* path, const std::string& text) {
  // SDCardManager::openFileForWrite: O_RDWR | O_CREAT | O_TRUNC.
  FsFile file = gVolume->open(path, O_RDWR | O_CREAT | O_TRUNC);
  if (!file) return false;
  const bool ok = file.write(text.data(), text.size()) == text.size() && file.sync();
  return file.close() && ok;
}

bool readWhole(const char* path, std::string& text) {
  FsFile file = gVolume->open(path, O_RDONLY);
  if (!file || file.isDir()) return false;
  text.assign(static_cast<size_t>(file.fileSize()), '\0');
  const bool ok = file.read(text.data(), text.size()) == static_cast<int>(text.size());
  file.close();
  return ok;
}

// PersistableStoreBase::recoverAtomicFile, without the JSON check of an orphan temporary
// file: a temporary file alone (no file, no backup) is promoted when complete, else removed.
bool recoverStore(const Store& store) {
  const std::string backup = std::string(store.path) + ".bak";
  const std::string temporary = std::string(store.path) + ".tmp";
  if (!atomic_file::recover(OPS, store.path, backup.c_str())) return false;
  if (gVolume->exists(store.path) || !gVolume->exists(temporary.c_str())) return true;
  std::string text;
  if (!readWhole(temporary.c_str(), text)) return false;
  if (text.size() == store.size) return gVolume->rename(temporary.c_str(), store.path);
  return removePath(temporary.c_str());
}

// PersistableStoreBase::writeDocToFileAtomic.
bool saveStore(const Store& store, int version) {
  const std::string backup = std::string(store.path) + ".bak";
  const std::string temporary = std::string(store.path) + ".tmp";
  if (!recoverStore(store)) {
    fprintf(stderr, "save %d: recovery of %s failed\n", version, store.path);
    return false;
  }
  if (!writeWhole(temporary.c_str(), content(store.path, version, store.size))) {
    fprintf(stderr, "save %d: writing %s failed\n", version, temporary.c_str());
    return false;
  }
  if (!atomic_file::publish(OPS, store.path, temporary.c_str(), backup.c_str())) {
    fprintf(stderr, "save %d: publishing %s failed\n", version, store.path);
    removePath(temporary.c_str());
    return false;
  }
  return true;
}

bool saveAll(int version) {
  bool ok = true;
  for (const Store& store : STORES) ok = saveStore(store, version) && ok;
  if (!writeWhole(IN_PLACE.path, content(IN_PLACE.path, version, IN_PLACE.size))) {
    fprintf(stderr, "save %d: rewriting %s failed\n", version, IN_PLACE.path);
    return false;
  }
  return ok;
}

void listDir(const std::string& path, std::vector<std::string>& out) {
  FsFile dir;
  if (!dir.open(gVolume, path.empty() ? "/" : path.c_str(), O_RDONLY)) return;
  FsFile entry;
  while (entry.openNext(&dir, O_RDONLY)) {
    char name[128];
    entry.getName(name, sizeof(name));
    const std::string child = path + "/" + name;
    if (entry.isDir()) {
      out.push_back(child + "/");
      entry.close();
      listDir(child, out);
    } else {
      std::string text(static_cast<size_t>(entry.fileSize()), '\0');
      entry.read(text.data(), text.size());
      char line[256];
      snprintf(line, sizeof(line), "%s %zu %08x", child.c_str(), text.size(), fnv(text));
      out.push_back(line);
      entry.close();
    }
  }
  dir.close();
}

void printListing() {
  std::vector<std::string> lines;
  listDir("", lines);
  std::sort(lines.begin(), lines.end());
  for (const auto& line : lines) printf("%s\n", line.c_str());
}

// Which version a file holds (1..3), 0 when it is none of them (data from another file).
int versionOf(const char* path, size_t size) {
  std::string text;
  if (!readWhole(path, text)) return -1;
  for (int version = 1; version <= 3; version++) {
    if (text == content(path, version, size)) return version;
  }
  return 0;
}

int boot() {
  // The next boot: every store recovers before anything else writes.
  for (const Store& store : STORES) {
    if (!recoverStore(store)) {
      fprintf(stderr, "recovery of %s failed\n", store.path);
      return 1;
    }
  }
  int before[3];
  for (size_t i = 0; i < 2; i++) before[i] = versionOf(STORES[i].path, STORES[i].size);
  before[2] = versionOf(IN_PLACE.path, IN_PLACE.size);
  for (size_t i = 0; i < 2; i++) {
    if (before[i] != 1 && before[i] != 2) {
      fprintf(stderr, "%s holds neither the old nor the new version after recovery (%d)\n", STORES[i].path, before[i]);
      return 1;
    }
  }
  // The in-place file may be empty or partial after a cut (that is why stores use the
  // temporary file); it must never hold another file's data, checked after the filler.

  // A large new file takes the free clusters: a cluster still used by an entry but marked
  // free would now hold the filler's data.
  const std::string filler = content(FILLER, 1, 40000);
  if (!writeWhole(FILLER, filler)) {
    fprintf(stderr, "filler write failed\n");
    return 1;
  }
  for (size_t i = 0; i < 2; i++) {
    if (versionOf(STORES[i].path, STORES[i].size) != before[i]) {
      fprintf(stderr, "%s changed under the filler: it shared clusters with it\n", STORES[i].path);
      return 1;
    }
  }
  // Then every file is written again: a chain freed under another entry would now be
  // rewritten (or freed) under the filler.
  if (!saveAll(3)) {
    fprintf(stderr, "save after recovery failed\n");
    return 1;
  }
  std::string check;
  if (!readWhole(FILLER, check) || check != filler) {
    fprintf(stderr, "the filler changed under the next save: it shared clusters with a store\n");
    return 1;
  }
  for (const Store& store : STORES) {
    if (versionOf(store.path, store.size) != 3) {
      fprintf(stderr, "%s does not hold the last save\n", store.path);
      return 1;
    }
  }
  if (versionOf(IN_PLACE.path, IN_PLACE.size) != 3) {
    fprintf(stderr, "%s does not hold the last rewrite\n", IN_PLACE.path);
    return 1;
  }
  printListing();
  return 0;
}

// The HalFile loop HalStorage::removeDir ran before (per-entry remove, then rmdir).
bool removeDirLoop(const std::string& path, bool safe) {
  FsFile dir = gVolume->open(path.c_str(), O_RDONLY);
  if (!dir || !dir.isDir()) return false;
  FsFile entry;
  char name[128];
  while (entry.openNext(&dir, O_RDONLY)) {
    const bool isDir = entry.isDir();
    entry.getName(name, sizeof(name));
    entry.close();
    const std::string child = path + "/" + name;
    const bool ok = isDir ? removeDirLoop(child, safe)
                          : (safe ? sdfat_safe::removeFile(*gVolume, child.c_str()) : gVolume->remove(child.c_str()));
    if (!ok) return false;
  }
  dir.close();
  return safe ? sdfat_safe::removeEmptyDir(*gVolume, path.c_str()) : gVolume->rmdir(path.c_str());
}

int removeDirBench(RamCard& card, int files, const std::string& way) {
  if (!gVolume->mkdir("/cache/sections", true)) return 2;
  for (int i = 0; i < files; i++) {
    char name[64];
    snprintf(name, sizeof(name), "/cache/entry_%04d.bin", i);
    if (!writeWhole(name, std::string(100, 'x'))) return 2;
    if (i % 10 == 0) {
      snprintf(name, sizeof(name), "/cache/sections/%04d.bin", i);
      if (!writeWhole(name, std::string(100, 'y'))) return 2;
    }
  }
  card.reads = 0;
  card.writes = 0;
  const bool ok = way == "tree"    ? sdfat_safe::removeTree(*gVolume, "/cache")
                  : way == "plain" ? removeDirLoop("/cache", false)
                                   : removeDirLoop("/cache", true);
  if (!ok || gVolume->exists("/cache")) {
    fprintf(stderr, "removal failed\n");
    return 1;
  }
  printf("%ld %ld\n", card.reads, card.writes);
  return 0;
}

// A full card refuses a write and gives the hand back; the files on it keep their content.
int fillCard() {
  constexpr char BIG[] = "/big.bin";
  const std::string block(4096, 'b');
  FsFile file = gVolume->open(BIG, O_WRONLY | O_CREAT | O_TRUNC);
  if (!file) return 2;
  size_t blocks = 0;
  while (file.write(block.data(), block.size()) == block.size()) blocks++;
  file.close();
  if (blocks == 0) {
    fprintf(stderr, "nothing could be written\n");
    return 1;
  }
  if (writeWhole(FILLER, content(FILLER, 1, 40000))) {
    fprintf(stderr, "a full card accepted a file\n");
    return 1;
  }
  for (const Store& store : STORES) {
    if (versionOf(store.path, store.size) != 1) {
      fprintf(stderr, "%s changed on the full card\n", store.path);
      return 1;
    }
  }
  if (!removePath(BIG) || !writeWhole(FILLER, content(FILLER, 1, 40000)) || !saveAll(2)) {
    fprintf(stderr, "no write after room was made\n");
    return 1;
  }
  return 0;
}

int usage() {
  fprintf(stderr, "usage: see the header of SafeWriteCutTest.cpp\n");
  return 2;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) return usage();
  const std::string mode = argv[1];
  RamCard card;
  if (!card.load(argv[2])) {
    fprintf(stderr, "cannot read %s\n", argv[2]);
    return 2;
  }
  FsVolume volume;
  if (!volume.begin(&card, true, 0) && !volume.begin(&card, true, 1)) {
    fprintf(stderr, "cannot mount %s\n", argv[2]);
    return 2;
  }
  gVolume = &volume;

  if (mode == "populate" && argc == 3) {
    const bool ok = volume.mkdir("/.orbitink", false) && saveAll(1) &&
                    // A stale temporary file of an earlier interrupted save, larger than the
                    // store: the next save truncates it (O_TRUNC) before writing.
                    writeWhole("/.orbitink/settings.json.tmp", content("stale", 1, 5000));
    return ok && card.save(argv[2]) ? 0 : 1;
  }
  if (mode == "list") {
    printListing();
    return 0;
  }
  if (mode == "fullcard" && argc == 3) {
    const int result = fillCard();
    return card.save(argv[2]) ? result : 2;
  }
  if (mode == "count" && argc == 3) {
    if (!saveAll(2)) {
      fprintf(stderr, "uncut save failed\n");
      return 1;
    }
    printf("%ld\n", card.writes);
    return 0;
  }
  if (mode == "cut" && argc == 5) {
    card.budget = atol(argv[4]);
    saveAll(2);
    return card.save(argv[3]) ? 0 : 1;
  }
  if (mode == "removedir" && argc == 5) {
    const int result = removeDirBench(card, atoi(argv[3]), argv[4]);
    return card.save(argv[2]) && result == 0 ? 0 : 1;
  }
  if (mode == "renamecut" && argc == 5) {
    bool ok = volume.mkdir("/c", false) && writeWhole("/c/a.bin", content("/c/a.bin", 1, 3000));
    // Enough entries that the new name lands in another directory sector than the old one
    // (in one sector, both entries reach the card in a single write: no cut between them).
    for (int i = 0; ok && i < 40; i++) {
      char name[32];
      snprintf(name, sizeof(name), "/c/other%02d.bin", i);
      ok = writeWhole(name, content(name, 1, 700));
    }
    if (!ok) return 2;
    card.budget = atol(argv[4]);
    volume.rename("/c/a.bin", "/c/b.bin");
    return card.save(argv[3]) ? 0 : 1;
  }
  if (mode == "shared") {
    FsFile a = volume.open("/c/a.bin", O_RDONLY);
    FsFile b = volume.open("/c/b.bin", O_RDONLY);
    return a && b && a.firstCluster() != 0 && a.firstCluster() == b.firstCluster() ? 0 : 1;
  }
  if (mode == "removetree" && argc == 4) {
    const bool removed = sdfat_safe::removeTree(volume, "/c") && !volume.exists("/c");
    const bool filled = writeWhole(FILLER, content(FILLER, 1, 40000));
    if (!removed) fprintf(stderr, "removeTree failed\n");
    return card.save(argv[3]) && removed && filled ? 0 : 1;
  }
  if (mode == "readonly" && argc == 3) {
    // L2 RO-1: the entry primitives ignore the FAT read-only attribute, SdFat remove() refuses
    // such a file (it opens it for writing first). The safe removes keep SdFat's answer.
    const auto readOnly = [&](const char* path) {
      if (!writeWhole(path, content(path, 1, 3000))) return false;
      FsFile file = volume.open(path, O_RDONLY);  // SdFat sets read-only only on a file not open for write
      const bool set = file && file.attrib(FS_ATTRIB_READ_ONLY);
      file.close();
      return set;
    };
    if (!volume.mkdir("/ro", false) || !readOnly("/ro/keep.bin") || !writeWhole("/ro/free.bin", content("f", 1, 900)) ||
        !readOnly("/keep.bin")) {
      fprintf(stderr, "cannot prepare read-only files\n");
      return 2;
    }
    bool ok = true;
    const auto expect = [&ok](const bool condition, const char* what) {
      if (!condition) fprintf(stderr, "read-only: %s\n", what);
      ok = ok && condition;
    };
    expect(!volume.remove("/keep.bin") && volume.exists("/keep.bin"), "SdFat remove() refuses a read-only file");
    expect(!sdfat_safe::removeFile(volume, "/keep.bin") && volume.exists("/keep.bin"), "removeFile refuses it too");
    expect(!sdfat_safe::removeTree(volume, "/ro") && volume.exists("/ro/keep.bin"), "removeTree keeps it");
    FsFile file = volume.open("/keep.bin", O_RDONLY);
    expect(file && file.attrib(0), "attribute cleared");
    file.close();
    expect(sdfat_safe::removeFile(volume, "/keep.bin") && !volume.exists("/keep.bin"), "then removed");
    return ok && card.save(argv[2]) ? 0 : 1;
  }
  if (mode == "boot" && argc == 4) {
    const int result = boot();
    return card.save(argv[3]) && result == 0 ? 0 : 1;
  }
  return usage();
}
