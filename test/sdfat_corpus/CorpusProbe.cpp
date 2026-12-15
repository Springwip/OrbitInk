// Directory reading of SdFat, before and after the OrbitInk patches 0005 (FAT long-name
// lookup) and 0009 (exFAT listing). Driven by test/scripts/test_sdfat_lookup_corpus.py,
// which builds this file once against the published SdFat 2.3.1 and once against the
// patched copy, and compares the two outputs on the same images.
//
//   CorpusProbe populate IMAGE       write the corpus with SdFat (published build)
//   CorpusProbe probe IMAGE NAMES    list every corpus folder, then open each listed and
//                                    each candidate name (file NAMES) by path
//   CorpusProbe series IMAGE         ALIAS-1: move 20 volumes of a series (long names that
//                                    share their first characters) into one folder; built
//                                    with millis() frozen, the worst case of a fast batch

#include <FsLib/FsLib.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

class RamCard : public FsBlockDeviceInterface {
 public:
  std::vector<uint8_t> bytes;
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
  bool syncDevice() override { return true; }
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
    if (static_cast<size_t>(sector) >= bytes.size() / 512) return false;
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

bool makeFile(FsVolume& volume, const std::string& path, size_t size) {
  FsFile file;
  if (!file.open(&volume, path.c_str(), O_WRONLY | O_CREAT | O_TRUNC)) {
    fprintf(stderr, "cannot create %s\n", path.c_str());
    return false;
  }
  std::string content(size, 'x');
  const bool ok = file.write(content.data(), size) == size;
  return file.close() && ok;
}

// Long names of every fragment count, 8.3 names, lower-case short names (stored with a
// long name), names that differ only in case or beyond the 8.3 alias, deletions in the
// middle (0xE5 entries) and more than 1,000 entries in one folder.
bool populate(FsVolume& volume) {
  const char* dirs[] = {"/mixed", "/big", "/craft", "/Deep Folder With A Long Name", "/.hidden-orbit"};
  for (const char* dir : dirs) {
    if (!volume.mkdir(dir, false)) return false;
  }
  std::vector<std::string> names = {"README.TXT",
                                    "readme2.txt",
                                    "ABCDEFGH.IJK",
                                    "a",
                                    "A1",
                                    "x.y",
                                    "Book One.epub",
                                    "Book One (2).epub",
                                    "MiXeD CaSe Name.epub",
                                    "trailing.dots..txt",
                                    "multi.part.name.tar.gz",
                                    ".dotfile",
                                    "..double",
                                    "UPPER LOWER.Epub",
                                    "12345678.123"};
  for (int length = 1; length <= 250; length += 13) {
    std::string name;
    for (int i = 0; i < length; i++) name.push_back(static_cast<char>('a' + (i * 7 + length) % 26));
    names.push_back(name + ".epub");
  }
  for (size_t i = 0; i < names.size(); i++) {
    if (!makeFile(volume, "/mixed/" + names[i], i * 37 % 3000)) return false;
  }
  for (int i = 0; i < 1100; i++) {
    char name[96];
    if (i % 3 == 0) {
      snprintf(name, sizeof(name), "/big/F%07d.BIN", i);
    } else {
      snprintf(name, sizeof(name), "/big/A rather long book title number %04d - Author Name.epub", i);
    }
    if (!makeFile(volume, name, i % 5 == 0 ? 600 : 0)) return false;
  }
  for (int i = 0; i < 1100; i += 7) {  // holes in the middle: 0xE5 entries
    char name[96];
    if (i % 3 == 0) {
      snprintf(name, sizeof(name), "/big/F%07d.BIN", i);
    } else {
      snprintf(name, sizeof(name), "/big/A rather long book title number %04d - Author Name.epub", i);
    }
    if (!volume.remove(name)) return false;
  }
  for (int i = 0; i < 12; i++) {
    char name[96];
    snprintf(name, sizeof(name), "/craft/craft file %02d with a name of three fragments.epub", i);
    if (!makeFile(volume, name, 100)) return false;
  }
  // A series: 20 long names sharing far more than their first 6 characters (ALIAS-1).
  if (!volume.mkdir("/series", false)) return false;
  for (int i = 1; i <= 20; i++) {
    char name[96];
    snprintf(name, sizeof(name), "/series/Les Rougon-Macquart %02d.epub", i);
    if (!makeFile(volume, name, 50)) return false;
  }
  return makeFile(volume, "/Deep Folder With A Long Name/inner long name file.txt", 10) &&
         makeFile(volume, "/.hidden-orbit/x", 1);
}

void probeDir(FsVolume& volume, const char* path, std::vector<std::string>& listed) {
  FsFile dir;
  if (!dir.open(&volume, path, O_RDONLY)) {
    printf("dir %s unopenable\n", path);
    return;
  }
  FsFile entry;
  int count = 0;
  while (entry.openNext(&dir, O_RDONLY)) {
    char name[260];
    entry.getName(name, sizeof(name));
    printf("list %s/%s size=%llu cluster=%lu\n", path, name, static_cast<unsigned long long>(entry.fileSize()),
           static_cast<unsigned long>(entry.firstCluster()));
    listed.push_back(std::string(path) + "/" + name);
    entry.close();
    count++;
  }
  printf("dir %s entries=%d\n", path, count);
  dir.close();
}

void probePath(FsVolume& volume, const std::string& path) {
  FsFile file;
  if (!file.open(&volume, path.c_str(), O_RDONLY)) {
    printf("open %s missing\n", path.c_str());
    return;
  }
  char name[260];
  file.getName(name, sizeof(name));
  printf("open %s -> %s size=%llu cluster=%lu\n", path.c_str(), name, static_cast<unsigned long long>(file.fileSize()),
         static_cast<unsigned long>(file.firstCluster()));
  file.close();
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) return 2;
  const std::string mode = argv[1];
  RamCard card;
  if (!card.load(argv[2])) return 2;
  FsVolume volume;
  if (!volume.begin(&card, true, 0) && !volume.begin(&card, true, 1)) return 2;
  if (mode == "populate") return populate(volume) && card.save(argv[2]) ? 0 : 1;
  if (mode == "probe" && argc == 4) {
    std::vector<std::string> listed;
    for (const char* dir :
         {"/", "/mixed", "/big", "/craft", "/series", "/Deep Folder With A Long Name", "/.hidden-orbit"}) {
      probeDir(volume, dir, listed);
    }
    for (const auto& path : listed) probePath(volume, path[1] == '/' ? path.substr(1) : path);
    FILE* names = fopen(argv[3], "r");
    char line[512];
    while (names && fgets(line, sizeof(line), names)) {
      line[strcspn(line, "\n")] = '\0';
      if (line[0]) probePath(volume, line);
    }
    if (names) fclose(names);
    return 0;
  }
  if (mode == "series") {
    // Files with plain 8.3 names (no alias to build), then moved in one batch under long
    // names that share their first characters: each move builds an alias in /moved.
    if (!volume.mkdir("/in", false) || !volume.mkdir("/moved", false)) return 2;
    for (int i = 1; i <= 20; i++) {
      char name[32];
      snprintf(name, sizeof(name), "/in/V%02d.EPU", i);
      if (!makeFile(volume, name, 100 + i)) return 2;
    }
    int moved = 0;
    for (int i = 1; i <= 20; i++) {
      char from[32];
      char to[96];
      snprintf(from, sizeof(from), "/in/V%02d.EPU", i);
      snprintf(to, sizeof(to), "/moved/Les Rougon-Macquart %02d - La serie complete.epub", i);
      if (!volume.rename(from, to)) {
        printf("move %02d failed\n", i);
        continue;
      }
      FsFile file;
      if (!file.open(&volume, to, O_RDONLY) || file.fileSize() != static_cast<uint64_t>(100 + i)) {
        printf("move %02d not found under its new name\n", i);
        continue;
      }
      file.close();
      moved++;
    }
    printf("moved %d of 20\n", moved);
    return moved == 20 ? 0 : 1;
  }
  return 2;
}
