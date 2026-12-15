// The /.orbitink/ migration on the real SdFat (patched, built for the host) over a FAT32
// or exFAT image held in memory. Driven by test/scripts/test_storage_migration_sdfat.py,
// which formats the images, checks them with fsck.vfat / fsck.exfat and compares listings.
//
//   SdFatCutTest populate IMAGE LAYOUT        write a test layout with SdFat
//   SdFatCutTest count IMAGE OP               sector writes of an uncut OP (migrate|revert)
//   SdFatCutTest cut IMAGE OUT OP N           OP with a power cut after N sector writes
//   SdFatCutTest run IMAGE OUT OP             OP to the end, then the listing on stdout
//   SdFatCutTest list IMAGE                   the listing (path, size, FNV-1a of content)

#include <FsLib/FsLib.h>
#include <StorageMigration.h>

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

// The migration's file operations on SdFat, as the device adapter does them over HalStorage.
class SdFatFs : public storage_migration::Fs {
 public:
  explicit SdFatFs(FsVolume& volume) : volume_(volume) {}

  bool exists(const char* path) override { return volume_.exists(path); }
  bool isDirectory(const char* path) override {
    FsFile file;
    if (!file.open(&volume_, path, O_RDONLY)) return false;
    const bool dir = file.isDir();
    file.close();
    return dir;
  }
  bool isEmptyDirectory(const char* path) override {
    FsFile dir;
    if (!dir.open(&volume_, path, O_RDONLY) || !dir.isDir()) return false;
    FsFile entry;
    const bool empty = !entry.openNext(&dir, O_RDONLY);
    entry.close();
    dir.close();
    return empty;
  }
  bool isSoundDirectory(const char* path) override {
    FsFile dir;
    if (!dir.open(&volume_, path, O_RDONLY) || !dir.isDir()) return false;
    // A folder always owns a cluster; a cut mkdir can leave the entry without one.
    if (dir.firstCluster() == 0) {
      dir.close();
      return false;
    }
    if (volume_.fatType() == FAT_TYPE_EXFAT) {
      dir.close();
      return true;  // exFAT folders have no "." and ".." entries
    }
    // The raw first two entries of the folder's cluster.
    uint8_t entries[64];
    const bool sound = dir.read(entries, sizeof(entries)) == static_cast<int>(sizeof(entries)) &&
                       memcmp(entries, ".          ", 11) == 0 && (entries[11] & 0x10) &&
                       memcmp(entries + 32, "..         ", 11) == 0 && (entries[43] & 0x10);
    dir.close();
    return sound;
  }
  uint32_t firstCluster(const char* path) override {
    FsFile file;
    if (!file.open(&volume_, path, O_RDONLY)) return 0;
    const uint32_t cluster = file.firstCluster();
    file.close();
    return cluster;
  }
  uint64_t fileSize(const char* path) override {
    FsFile file;
    if (!file.open(&volume_, path, O_RDONLY)) return 0;
    const uint64_t size = file.isDir() ? 0 : file.fileSize();
    file.close();
    return size;
  }
  bool rename(const char* from, const char* to) override { return volume_.rename(from, to); }
  bool removeEmptyDirectory(const char* path) override {
    FsFile dir;
    if (!dir.open(&volume_, path, O_RDONLY) || !dir.isDir()) return false;
    FsFile entry;
    if (isSoundDirectory(path) && entry.openNext(&dir, O_RDONLY)) return false;  // not empty
    return dir.removeEntryFirst();
  }
  bool removeFile(const char* path) override {
    FsFile file;
    if (!file.open(&volume_, path, O_RDONLY) || file.isDir()) return false;
    return file.removeEntryFirst();
  }
  bool removeEntryOnly(const char* path) override {
    FsFile file;
    if (!file.open(&volume_, path, O_RDONLY)) return false;
    return file.removeEntryOnly();
  }
  bool mkdir(const char* path) override { return volume_.mkdir(path, false); }
  int readFile(const char* path, char* buffer, size_t capacity) override {
    FsFile file;
    if (!file.open(&volume_, path, O_RDONLY) || file.isDir()) return -1;
    const int length = file.read(buffer, capacity);
    file.close();
    return length;
  }
  bool writeFileInPlace(const char* path, const char* data, size_t length) override {
    FsFile file;
    if (!file.open(&volume_, path, O_RDWR | O_CREAT)) return false;
    const uint64_t size = file.fileSize();
    const bool ok =
        (size == 0 || size == length) && file.seekSet(0) && file.write(data, length) == length && file.sync();
    return file.close() && ok;
  }

 private:
  FsVolume& volume_;
};

uint32_t fnv(const std::string& text) {
  uint32_t hash = 2166136261u;
  for (const unsigned char c : text) hash = (hash ^ c) * 16777619u;
  return hash;
}

void listDir(FsVolume& volume, const std::string& path, std::vector<std::string>& out) {
  FsFile dir;
  if (!dir.open(&volume, path.empty() ? "/" : path.c_str(), O_RDONLY)) return;
  FsFile entry;
  while (entry.openNext(&dir, O_RDONLY)) {
    char name[128];
    entry.getName(name, sizeof(name));
    const std::string child = path + "/" + name;
    if (entry.isDir()) {
      out.push_back(child + "/");
      entry.close();
      listDir(volume, child, out);
    } else {
      std::string content(static_cast<size_t>(entry.fileSize()), '\0');
      entry.read(content.data(), content.size());
      char line[256];
      snprintf(line, sizeof(line), "%s %zu %08x", child.c_str(), content.size(), fnv(content));
      out.push_back(line);
      entry.close();
    }
  }
  dir.close();
}

void printListing(FsVolume& volume) {
  std::vector<std::string> lines;
  listDir(volume, "", lines);
  std::sort(lines.begin(), lines.end());
  for (const auto& line : lines) printf("%s\n", line.c_str());
}

bool put(FsVolume& volume, const char* path, size_t size, char fill) {
  // Parents first; content spans several clusters so a freed chain would show.
  std::string parent(path);
  for (size_t slash = parent.find('/', 1); slash != std::string::npos; slash = parent.find('/', slash + 1)) {
    const std::string dir = parent.substr(0, slash);
    if (!volume.exists(dir.c_str()) && !volume.mkdir(dir.c_str(), false)) return false;
  }
  FsFile file;
  if (!file.open(&volume, path, O_WRONLY | O_CREAT | O_TRUNC)) return false;
  std::string content(size, fill);
  for (size_t i = 0; i < size; i++) content[i] = static_cast<char>(fill + (i % 7));
  const bool ok = file.write(content.data(), size) == size;
  return file.close() && ok;
}

bool populate(FsVolume& volume, const std::string& layout) {
  bool ok = put(volume, "/.crosspoint/crossink-settings.json", 300, 'a') &&
            put(volume, "/.crosspoint/state.json", 40, 'b') &&
            put(volume, "/.crosspoint/epub_1234567890/book.bin", 9000, 'c') &&
            put(volume, "/.crosspoint/epub_1234567890/sections/0.bin", 2100, 'd') &&
            put(volume, "/.crosspoint/empty.bin", 0, 'e') && put(volume, "/book.epub", 5000, 'f');
  if (layout == "crossink" || layout == "conflicts") {
    ok = ok && put(volume, "/.crossink/sync.log", 1500, 'g') && put(volume, "/.crossink/sync.previous.log", 700, 'h') &&
         put(volume, "/.crossink/server.txt", 30, 'i') && put(volume, "/.crossink/hyphenation/fr.bin", 4000, 'j') &&
         put(volume, "/.crossink/languages/fonts/a.bin", 3000, 'k') &&
         put(volume, "/.crossink-stats-backup/stats-1.bin", 1200, 'l');
  }
  if (layout == "conflicts") {
    ok = ok && put(volume, "/.crossink/notes.txt", 100, 'm') && put(volume, "/.crosspoint/sync.log", 800, 'n');
  }
  if (layout == "emptytarget") {
    // A zero-length target holds nothing: the migration replaces it (so revert does not
    // bring it back).
    ok = ok && put(volume, "/.crossink/server.txt", 30, 'i') && put(volume, "/.crosspoint/server.txt", 0, 'o');
  }
  if (layout == "foreignjournal") {
    // A foreign file where the migration writes its journal (another size than the
    // record): it goes, entry first, before the record is written. Several clusters, so
    // a cut between the entry and its clusters would show as a freed chain still in use.
    ok = ok && put(volume, "/.crosspoint/migration.txt", 3000, 'p');
  }
  return ok;
}

int usage() {
  fprintf(stderr, "usage: see the header of SdFatCutTest.cpp\n");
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
  SdFatFs fs(volume);
  auto operate = [&](const std::string& op) {
    return op == "revert" ? storage_migration::revert(fs, "test") : storage_migration::migrate(fs, "test");
  };

  if (mode == "populate" && argc == 4) {
    if (!populate(volume, argv[3]) || !card.save(argv[2])) return 1;
    return 0;
  }
  if (mode == "list") {
    printListing(volume);
    return 0;
  }
  if (mode == "count" && argc == 4) {
    const auto report = operate(argv[3]);
    if (report.outcome == storage_migration::Outcome::Failed) {
      fprintf(stderr, "failed: %s\n", report.failedStep);
      return 1;
    }
    printf("%ld\n", card.writes);
    return 0;
  }
  if (mode == "cut" && argc == 6) {
    card.budget = atol(argv[5]);
    operate(argv[4]);
    return card.save(argv[3]) ? 0 : 1;
  }
  if (mode == "run" && argc == 5) {
    const auto report = operate(argv[4]);
    if (report.outcome == storage_migration::Outcome::Failed) {
      fprintf(stderr, "failed: %s\n", report.failedStep);
      return 1;
    }
    printf("outcome %d conflicts %s\n", static_cast<int>(report.outcome), report.conflictNames);
    printListing(volume);
    return card.save(argv[3]) ? 0 : 1;
  }
  return usage();
}
