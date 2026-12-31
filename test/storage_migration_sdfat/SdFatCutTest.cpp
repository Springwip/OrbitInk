// The /.orbitink/ migration on the real SdFat (patched, built for the host) over a FAT32
// or exFAT image held in memory. Driven by test/scripts/test_storage_migration_sdfat.py,
// which formats the images, checks them with fsck.vfat / fsck.exfat and compares listings.
//
//   SdFatCutTest populate IMAGE LAYOUT        write a test layout with SdFat
//   SdFatCutTest count IMAGE OP               sector writes of an uncut OP (migrate|revert)
//   SdFatCutTest cut IMAGE OUT OP N           OP with a power cut after N sector writes
//   SdFatCutTest run IMAGE OUT OP             OP to the end, then the listing on stdout
//   SdFatCutTest loops IMAGE                  a folder moved into itself is refused, nothing is lost
//   SdFatCutTest list IMAGE                   the listing (path, size, FNV-1a of content)

#include <FsLib/FsLib.h>
#include <SdFatMigrationFs.h>
#include <SdFatSafeRemove.h>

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

using SdFatFs = storage_migration::SdFatMigrationFs<FsVolume>;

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

// HalStorage::rename on the device. SdFat itself accepts the first kind of move: the folder's
// entry then hangs below the folder, out of reach from the root, with every book in it.
bool loops(FsVolume& volume) {
  bool ok = volume.mkdir("/Books/Series/Tome", true) && put(volume, "/Books/one.epub", 3000, '1') &&
            put(volume, "/Books/Series/two.epub", 3000, '2') && volume.mkdir("/Books 2", true);
  const auto expect = [&](const char* from, const char* to, const bool moved) {
    const bool result = sdfat_safe::rename(volume, from, to);
    const bool there = volume.exists(moved ? to : from);
    if (result == moved && there) return;
    fprintf(stderr, "%s -> %s: returned %d, %s\n", from, to, result, there ? "in place" : "LOST");
    ok = false;
  };
  if (!ok) fprintf(stderr, "cannot write the test folders\n");
  for (const char* to : {"/Books/Books", "/Books/Series/Books", "/Books/Series/Tome/Books", "/books/SERIES/Books",
                         "//Books//Books", "Books/Books"})
    expect("/Books", to, false);
  expect("/Books/Series", "/Books/Series/Tome/Series", false);
  // Ordinary moves still work: a sibling with the same start, a deeper folder, a new name or case.
  expect("/Books/Series", "/Books 2/Series", true);
  expect("/Books 2", "/Books/Moved", true);
  expect("/Books/one.epub", "/Books/Moved/Series/one.epub", true);
  expect("/Books", "/Library", true);
  return ok && volume.exists("/Library/Moved/Series/one.epub") && volume.exists("/Library/Moved/Series/two.epub") &&
         volume.exists("/Library/Moved/Series/Tome");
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
  if (mode == "loops") return loops(volume) && card.save(argv[2]) ? 0 : 1;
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
