#include <BootAttempts.h>
#include <StorageMigration.h>
#include <gtest/gtest.h>

#include <cstdio>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

// The /.orbitink/ migration against a fake card that behaves like SdFat where it matters:
// mkdir and rename refuse an existing target, mkdir writes a zero-length file entry before
// it becomes a folder, a directory rename creates a real empty folder first, then points the new entry at the old
// folder's clusters, then deletes the old entry; removing or truncating an entry frees clusters another entry may still
// use. A power cut is simulated after every single write; the next boot replays the call on what the card holds and
// must reach exactly the state of an uninterrupted run, with no shared or freed cluster left in the tree. The real
// SdFat on FAT32 and exFAT images is exercised separately (test/scripts/test_storage_migration_sdfat.py).

namespace {

uint32_t referenceCrc32(const std::string& data) {
  uint32_t crc = 0xFFFFFFFFu;
  for (unsigned char byte : data) {
    crc ^= byte;
    for (int bit = 0; bit < 8; bit++) crc = (crc & 1u) ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
  }
  return ~crc;
}

// A journal record as the firmware writes it: 238 bytes of lines padded with spaces, then
// the CRC-32 of those 238 bytes and "end" (256 bytes).
std::string journalRecord(const std::string& lines) {
  std::string body = lines;
  body.resize(238, ' ');
  char tail[19];
  snprintf(tail, sizeof(tail), "\ncrc=%08lx\nend\n", static_cast<unsigned long>(referenceCrc32(body)));
  return body + tail;
}

using storage_migration::Fs;
using storage_migration::Outcome;
using storage_migration::Report;

struct Node {
  bool dir = false;
  bool sound = true;  // a folder's "." and ".." are on the card
  uint32_t cluster = 0;
  bool freed = false;
  std::string data;
  std::map<std::string, std::shared_ptr<Node>> children;
};

class FakeCard : public Fs {
 public:
  FakeCard() : root_(std::make_shared<Node>()) { root_->dir = true; }

  // Test setup, outside the write budget.
  void put(const std::string& path, const std::string& data) {
    auto parent = makeParents(path);
    auto node = std::make_shared<Node>();
    node->data = data;
    node->cluster = data.empty() ? 0 : next_++;
    parent->children[leaf(path)] = node;
  }
  void putDir(const std::string& path) {
    auto parent = makeParents(path);
    if (parent->children.count(leaf(path))) return;
    auto node = std::make_shared<Node>();
    node->dir = true;
    node->cluster = next_++;
    parent->children[leaf(path)] = node;
  }
  // Two entries on one folder, as a rename cut after its second write leaves.
  void alias(const std::string& existing, const std::string& extra) {
    auto node = find(existing);
    ASSERT_TRUE(node);
    makeParents(extra)->children[leaf(extra)] = node;
  }

  void cutAfter(long writes) {
    budget_ = writes;
    off_ = false;
  }
  void powerOn() {
    budget_ = -1;
    off_ = false;
  }
  long writes() const { return writes_; }

  // Every entry, as path -> content ("<dir>" for folders); migration journals left out.
  std::map<std::string, std::string> snapshot(bool withJournals = false) const {
    std::map<std::string, std::string> out;
    walk(root_, "", out, withJournals);
    return out;
  }

  // No folder or file reachable twice, none whose clusters were freed.
  std::string damage() const {
    std::set<const Node*> seen;
    std::string problem;
    check(root_, "", seen, problem);
    return problem;
  }

  bool exists(const char* path) override { return !off_ && find(path) != nullptr; }
  bool isDirectory(const char* path) override {
    auto node = off_ ? nullptr : find(path);
    return node && node->dir;
  }
  bool isEmptyDirectory(const char* path) override {
    auto node = off_ ? nullptr : find(path);
    return node && node->dir && node->children.empty();
  }
  uint32_t firstCluster(const char* path) override {
    auto node = off_ ? nullptr : find(path);
    return node ? node->cluster : 0;
  }
  uint64_t fileSize(const char* path) override {
    auto node = off_ ? nullptr : find(path);
    return node && !node->dir ? node->data.size() : 0;
  }
  bool rename(const char* from, const char* to) override {
    auto node = find(from);
    auto source = parentOf(from);
    auto target = parentOf(to);
    if (off_ || !node || !target || find(to)) return false;
    const std::string name = leaf(to);
    if (node->dir) {
      // FatFile::rename: mkdir the new entry, copy the old entry into it, delete the old
      // entry, free the temporary cluster.
      if (!write()) return false;
      auto temporary = std::make_shared<Node>();
      target->children[name] = temporary;  // mkdir writes a zero-length file entry first
      if (!write()) return false;
      temporary->dir = true;  // then the folder entry, before its "." and ".."
      temporary->sound = false;
      temporary->cluster = next_++;
      if (!write()) return false;
      temporary->sound = true;
      if (!write()) return false;
      target->children[name] = node;
      if (!write()) return false;
      source->children.erase(leaf(from));
      return write();
    }
    if (!write()) return false;
    target->children[name] = node;
    if (!write()) return false;
    source->children.erase(leaf(from));
    return true;
  }
  bool isSoundDirectory(const char* path) override {
    auto node = off_ ? nullptr : find(path);
    return node && node->dir && node->sound;
  }
  bool removeEmptyDirectory(const char* path) override {
    auto node = find(path);
    if (off_ || !node || !node->dir || (node->sound && !node->children.empty()) || !write()) return false;
    node->freed = true;
    parentOf(path)->children.erase(leaf(path));
    return true;
  }
  bool removeFile(const char* path) override {
    auto node = find(path);
    if (off_ || !node || node->dir || !write()) return false;
    if (node->cluster) node->freed = true;
    parentOf(path)->children.erase(leaf(path));
    return true;
  }
  bool removeEntryOnly(const char* path) override {
    auto node = find(path);
    if (off_ || !node || !write()) return false;
    parentOf(path)->children.erase(leaf(path));
    return true;
  }
  bool mkdir(const char* path) override {
    auto parent = parentOf(path);
    if (off_ || !parent || find(path) || !write()) return false;
    auto node = std::make_shared<Node>();  // a zero-length file entry, then a folder,
    parent->children[leaf(path)] = node;   // then its "." and ".."
    if (!write()) return false;
    node->dir = true;
    node->sound = false;
    node->cluster = next_++;
    if (!write()) return false;
    node->sound = true;
    return true;
  }
  int readFile(const char* path, char* buffer, size_t capacity) override {
    auto node = off_ ? nullptr : find(path);
    if (!node || node->dir) return -1;
    const size_t length = std::min(capacity, node->data.size());
    node->data.copy(buffer, length);
    return static_cast<int>(length);
  }
  bool writeFileInPlace(const char* path, const char* data, size_t length) override {
    auto parent = parentOf(path);
    if (off_ || !parent) return false;
    auto node = find(path);
    if (node && (node->dir || (!node->data.empty() && node->data.size() != length))) return false;
    if (node && !node->data.empty()) {
      // Same size, same clusters: one sector rewritten in place.
      if (!write()) return false;
      node->data.assign(data, length);
      return true;
    }
    // A new file: the entry first (empty), then the data and the size.
    if (!write()) return false;
    if (!node) {
      node = std::make_shared<Node>();
      parent->children[leaf(path)] = node;
    }
    if (!write()) return false;
    node->data.assign(data, length);
    node->cluster = length ? next_++ : 0;
    return true;
  }

 private:
  bool write() {
    if (off_) return false;
    if (budget_ == 0) {
      off_ = true;
      return false;
    }
    if (budget_ > 0) budget_--;
    writes_++;
    return true;
  }
  static std::string leaf(const std::string& path) { return path.substr(path.rfind('/') + 1); }
  std::shared_ptr<Node> find(const std::string& path) const {
    auto node = root_;
    size_t start = 1;
    while (node && start <= path.size()) {
      const size_t end = path.find('/', start);
      const std::string part = path.substr(start, end == std::string::npos ? std::string::npos : end - start);
      if (!node->dir) return nullptr;
      auto it = node->children.find(part);
      node = it == node->children.end() ? nullptr : it->second;
      if (end == std::string::npos) break;
      start = end + 1;
    }
    return node;
  }
  std::shared_ptr<Node> parentOf(const std::string& path) const {
    const size_t slash = path.rfind('/');
    if (slash == 0) return root_;
    auto node = find(path.substr(0, slash));
    return node && node->dir ? node : nullptr;
  }
  std::shared_ptr<Node> makeParents(const std::string& path) {
    auto node = root_;
    size_t start = 1;
    for (size_t end = path.find('/', start); end != std::string::npos; end = path.find('/', start)) {
      auto& child = node->children[path.substr(start, end - start)];
      if (!child) {
        child = std::make_shared<Node>();
        child->dir = true;
        child->cluster = next_++;
      }
      node = child;
      start = end + 1;
    }
    return node;
  }
  static void walk(const std::shared_ptr<Node>& node, const std::string& path, std::map<std::string, std::string>& out,
                   bool withJournals) {
    for (const auto& [name, child] : node->children) {
      if (!withJournals && name.rfind("migration.", 0) == 0) continue;
      const std::string childPath = path + "/" + name;
      out[childPath] = child->dir ? "<dir>" : child->data;
      if (child->dir) walk(child, childPath, out, withJournals);
    }
  }
  static void check(const std::shared_ptr<Node>& node, const std::string& path, std::set<const Node*>& seen,
                    std::string& problem) {
    for (const auto& [name, child] : node->children) {
      const std::string childPath = path + "/" + name;
      if (child->freed && problem.empty()) problem = "freed clusters still used by " + childPath;
      if (!seen.insert(child.get()).second && problem.empty()) problem = "two entries share " + childPath;
      if (child->dir && !child->sound && problem.empty()) problem = "no . and .. in " + childPath;
      if (child->dir) check(child, childPath, seen, problem);
    }
  }

  std::shared_ptr<Node> root_;
  uint32_t next_ = 100;
  long budget_ = -1;
  long writes_ = 0;
  bool off_ = false;
};

using Layout = void (*)(FakeCard&);

void crossPointOnly(FakeCard& card) {
  card.put("/.crosspoint/crossink-settings.json", "{\"a\":1}");
  card.put("/.crosspoint/state.json", "{}");
  card.put("/.crosspoint/epub_1/book.bin", "BOOK");
  card.put("/.crosspoint/empty.bin", "");
}

void crossInk(FakeCard& card) {
  crossPointOnly(card);
  card.put("/.crossink/sync.log", "sync");
  card.put("/.crossink/sync.previous.log", "previous");
  card.put("/.crossink/server.txt", "server");
  card.put("/.crossink/hyphenation/fr.bin", "fr");
  card.put("/.crossink/languages/fonts/a.bin", "font");
  card.put("/.crossink-stats-backup/stats-1.bin", "stats");
}

void crossInkWithStrangers(FakeCard& card) {
  crossInk(card);
  card.put("/.crossink/notes.txt", "unknown item stays");  // not in the fixed list
  card.put("/.crosspoint/sync.log", "already there");      // conflict: kept on both sides
}

void crossInkWithEmptyTarget(FakeCard& card) {
  crossInk(card);
  card.put("/.crosspoint/server.txt", "");  // a zero-length target holds nothing: replaced
}

void emptyCard(FakeCard& card) { card.put("/book.epub", "EPUB"); }

void runToEnd(FakeCard& card, const char* version = "0.1.0-beta.3") {
  card.powerOn();
  const Report report = storage_migration::migrate(card, version);
  ASSERT_NE(report.outcome, Outcome::Failed) << report.failedStep;
}

std::map<std::string, std::string> uninterrupted(Layout layout) {
  FakeCard card;
  layout(card);
  runToEnd(card);
  return card.snapshot();
}

long writesOfFullRun(Layout layout) {
  FakeCard card;
  layout(card);
  runToEnd(card);
  return card.writes();
}

TEST(StorageMigration, MovesTheCrossInkLayoutIntoOneFolder) {
  FakeCard card;
  crossInk(card);
  const Report report = storage_migration::migrate(card, "0.1.0-beta.3");
  EXPECT_EQ(report.outcome, Outcome::Migrated);
  EXPECT_EQ(report.conflicts, 0);
  const std::map<std::string, std::string> expected = {
      {"/.orbitink", "<dir>"},
      {"/.orbitink/crossink-settings.json", "{\"a\":1}"},
      {"/.orbitink/state.json", "{}"},
      {"/.orbitink/epub_1", "<dir>"},
      {"/.orbitink/epub_1/book.bin", "BOOK"},
      {"/.orbitink/empty.bin", ""},
      {"/.orbitink/sync.log", "sync"},
      {"/.orbitink/sync.previous.log", "previous"},
      {"/.orbitink/server.txt", "server"},
      {"/.orbitink/hyphenation", "<dir>"},
      {"/.orbitink/hyphenation/fr.bin", "fr"},
      {"/.orbitink/languages", "<dir>"},
      {"/.orbitink/languages/fonts", "<dir>"},
      {"/.orbitink/languages/fonts/a.bin", "font"},
      {"/.orbitink/stats-backup", "<dir>"},
      {"/.orbitink/stats-backup/stats-1.bin", "stats"},
  };
  EXPECT_EQ(card.snapshot(), expected);
  EXPECT_EQ(card.damage(), "");
  char journal[257] = {};
  ASSERT_EQ(card.readFile("/.orbitink/migration.txt", journal, 256), 256);  // fixed-size record
  EXPECT_EQ(std::string(journal).rfind("state=done\nversion=0.1.0-beta.3\nconflicts=\n", 0), 0u) << journal;
  EXPECT_EQ(std::string(journal, 256), journalRecord("state=done\nversion=0.1.0-beta.3\nconflicts=\n"));
  EXPECT_EQ(std::string(journal).substr(251), "\nend\n");

  // Every later boot: nothing to do, nothing written.
  const long before = card.writes();
  EXPECT_EQ(storage_migration::migrate(card, "0.1.0-beta.3").outcome, Outcome::AlreadyDone);
  EXPECT_EQ(card.writes(), before);
}

TEST(StorageMigration, KeepsBothSidesOfAConflictAndUnknownItems) {
  FakeCard card;
  crossInkWithStrangers(card);
  const Report report = storage_migration::migrate(card, "v");
  EXPECT_EQ(report.outcome, Outcome::Migrated);
  EXPECT_EQ(report.conflicts, 1);
  EXPECT_STREQ(report.conflictNames, "sync.log");
  const auto after = card.snapshot();
  EXPECT_EQ(after.at("/.orbitink/sync.log"), "already there");
  EXPECT_EQ(after.at("/.crossink/sync.log"), "sync");
  EXPECT_EQ(after.at("/.crossink/notes.txt"), "unknown item stays");
  EXPECT_EQ(card.damage(), "");
}

TEST(StorageMigration, ReplacesAZeroLengthTarget) {
  FakeCard card;
  crossInkWithEmptyTarget(card);
  const Report report = storage_migration::migrate(card, "v");
  EXPECT_EQ(report.conflicts, 0);
  EXPECT_EQ(card.snapshot().at("/.orbitink/server.txt"), "server");
  EXPECT_FALSE(card.exists("/.crossink"));
  EXPECT_EQ(card.damage(), "");
}

TEST(StorageMigration, CreatesTheFolderOnAnEmptyCard) {
  FakeCard card;
  emptyCard(card);
  EXPECT_EQ(storage_migration::migrate(card, "v").outcome, Outcome::Fresh);
  EXPECT_TRUE(card.isDirectory("/.orbitink"));
  EXPECT_EQ(storage_migration::migrate(card, "v").outcome, Outcome::AlreadyDone);
}

// The heart of lot B: a cut after every write, then a normal boot.
void expectEveryCutRecovers(Layout layout) {
  const auto expected = uninterrupted(layout);
  const long total = writesOfFullRun(layout);
  ASSERT_GT(total, 0);
  for (long cut = 0; cut <= total; cut++) {
    FakeCard card;
    layout(card);
    card.cutAfter(cut);
    storage_migration::migrate(card, "v");
    runToEnd(card);
    EXPECT_EQ(card.snapshot(), expected) << "cut after " << cut << " of " << total << " writes";
    EXPECT_EQ(card.damage(), "") << "cut after " << cut;
    // And a second cut during the recovery itself.
    for (long again = 0; again <= 12; again++) {
      FakeCard twice;
      layout(twice);
      twice.cutAfter(cut);
      storage_migration::migrate(twice, "v");
      twice.cutAfter(again);
      storage_migration::migrate(twice, "v");
      runToEnd(twice);
      EXPECT_EQ(twice.snapshot(), expected) << "cuts after " << cut << " then " << again;
      EXPECT_EQ(twice.damage(), "") << "cuts after " << cut << " then " << again;
    }
  }
}

TEST(StorageMigration, EveryCutOfACrossPointMigrationRecovers) { expectEveryCutRecovers(crossPointOnly); }
TEST(StorageMigration, EveryCutOfACrossInkMigrationRecovers) { expectEveryCutRecovers(crossInk); }
TEST(StorageMigration, EveryCutWithConflictsRecovers) { expectEveryCutRecovers(crossInkWithStrangers); }
TEST(StorageMigration, EveryCutWithAZeroLengthTargetRecovers) { expectEveryCutRecovers(crossInkWithEmptyTarget); }
TEST(StorageMigration, EveryCutOnAnEmptyCardRecovers) { expectEveryCutRecovers(emptyCard); }

TEST(StorageMigration, ErasesOnlyTheStaleEntryOfACutFolderRename) {
  FakeCard card;
  crossPointOnly(card);
  card.put("/.crosspoint/migration.txt", journalRecord("state=started\nversion=v\nconflicts=\n"));
  card.alias("/.crosspoint", "/.orbitink");  // cut state 2
  const Report report = storage_migration::migrate(card, "v");
  EXPECT_EQ(report.outcome, Outcome::Migrated);
  EXPECT_TRUE(report.resumed);
  EXPECT_TRUE(report.staleEntryErased);
  EXPECT_FALSE(card.exists("/.crosspoint"));
  EXPECT_EQ(card.snapshot().at("/.orbitink/epub_1/book.bin"), "BOOK");
  EXPECT_EQ(card.damage(), "");
}

TEST(StorageMigration, AdoptsARenamedFolderWhoseJournalWasLost) {
  FakeCard card;
  card.put("/.orbitink/crossink-settings.json", "{}");
  const Report report = storage_migration::migrate(card, "v");
  EXPECT_EQ(report.outcome, Outcome::Migrated);
  EXPECT_TRUE(report.adoptedWithoutJournal);
  EXPECT_EQ(storage_migration::migrate(card, "v").outcome, Outcome::AlreadyDone);
}

TEST(StorageMigration, SetsAsideAnIncompleteFolderAndMigratesTheRealData) {
  FakeCard card;
  crossPointOnly(card);
  card.put("/.orbitink/stray.bin", "written before the migration");
  const Report report = storage_migration::migrate(card, "v");
  EXPECT_EQ(report.outcome, Outcome::Migrated);
  EXPECT_TRUE(report.partialSetAside);
  const auto after = card.snapshot();
  EXPECT_EQ(after.at("/.orbitink-partial-1/stray.bin"), "written before the migration");
  EXPECT_EQ(after.at("/.orbitink/epub_1/book.bin"), "BOOK");
  EXPECT_EQ(card.damage(), "");
}

TEST(StorageMigration, ArchivesAnOlderFirmwaresOwnFolderTwiceThenKeepsIt) {
  FakeCard card;
  crossPointOnly(card);
  runToEnd(card);
  for (int round = 1; round <= 3; round++) {
    card.put("/.crosspoint/crossink-settings.json", "older firmware " + std::to_string(round));
    const Report report = storage_migration::migrate(card, "v");
    ASSERT_NE(report.outcome, Outcome::Failed) << report.failedStep;
    EXPECT_EQ(report.legacyArchived, round <= 2) << round;
    EXPECT_EQ(report.legacyLimitReached, round == 3) << round;
  }
  const auto after = card.snapshot();
  EXPECT_EQ(after.at("/.orbitink/legacy/crosspoint-1/crossink-settings.json"), "older firmware 1");
  EXPECT_EQ(after.at("/.orbitink/legacy/crosspoint-2/crossink-settings.json"), "older firmware 2");
  EXPECT_EQ(after.at("/.crosspoint/crossink-settings.json"), "older firmware 3");  // nothing deleted
  EXPECT_EQ(after.at("/.orbitink/crossink-settings.json"), "{\"a\":1}");
  EXPECT_EQ(card.damage(), "");
}

TEST(StorageMigration, RefusesWhenTheCardRefusesTheFirstWrite) {
  FakeCard card;
  crossInk(card);
  const auto before = card.snapshot();
  card.cutAfter(0);  // read-only card: no write ever lands
  const Report report = storage_migration::migrate(card, "v");
  EXPECT_EQ(report.outcome, Outcome::Failed);
  ASSERT_NE(report.failedStep, nullptr);
  card.powerOn();
  EXPECT_EQ(card.snapshot(), before);  // and no empty /.orbitink beside the data
}

// Revert: back to the exact old layout (journal aside), then forward again.
TEST(StorageMigration, RevertRestoresTheOldLayoutAndMigratesAgain) {
  for (Layout layout : {crossPointOnly, crossInk, crossInkWithStrangers}) {
    FakeCard card;
    layout(card);
    const auto original = card.snapshot();
    runToEnd(card);
    const auto migrated = card.snapshot();
    const Report reverted = storage_migration::revert(card, "v");
    ASSERT_EQ(reverted.outcome, Outcome::Reverted) << (reverted.failedStep ? reverted.failedStep : "");
    EXPECT_EQ(card.snapshot(), original);
    EXPECT_EQ(card.damage(), "");
    runToEnd(card);
    EXPECT_EQ(card.snapshot(), migrated);
  }
}

TEST(StorageMigration, EveryCutOfARevertRecoversEitherWay) {
  for (Layout layout : {crossPointOnly, crossInk, crossInkWithStrangers}) {
    FakeCard reference;
    layout(reference);
    const auto original = reference.snapshot();
    runToEnd(reference);
    const auto migrated = reference.snapshot();
    const long start = reference.writes();
    ASSERT_EQ(storage_migration::revert(reference, "v").outcome, Outcome::Reverted);
    const long total = reference.writes() - start;
    for (long cut = 0; cut <= total; cut++) {
      // The rollback is retried: the old layout comes back whole.
      FakeCard retried;
      layout(retried);
      runToEnd(retried);
      retried.cutAfter(cut);
      storage_migration::revert(retried, "v");
      retried.powerOn();
      const Report again = storage_migration::revert(retried, "v");
      EXPECT_EQ(again.outcome, Outcome::Reverted) << "cut " << cut;
      EXPECT_EQ(retried.snapshot(), original) << "cut " << cut;
      EXPECT_EQ(retried.damage(), "") << "cut " << cut;
      // Or the current firmware boots again: the migrated layout comes back whole.
      FakeCard rebooted;
      layout(rebooted);
      runToEnd(rebooted);
      rebooted.cutAfter(cut);
      storage_migration::revert(rebooted, "v");
      runToEnd(rebooted);
      EXPECT_EQ(rebooted.snapshot(), migrated) << "cut " << cut;
      EXPECT_EQ(rebooted.damage(), "") << "cut " << cut;
    }
  }
}

TEST(StorageMigration, RevertRefusesWhenAnOlderFolderCannotBeArchived) {
  FakeCard card;
  crossPointOnly(card);
  runToEnd(card);
  card.put("/.orbitink/legacy/crosspoint-1/x", "1");
  card.put("/.orbitink/legacy/crosspoint-2/x", "2");
  card.put("/.crosspoint/x", "3");
  const auto before = card.snapshot();
  const Report report = storage_migration::revert(card, "v");
  EXPECT_EQ(report.outcome, Outcome::Failed);
  EXPECT_EQ(card.snapshot(), before);
}

TEST(StorageMigration, ATruncatedJournalIsNotTrusted) {
  // A journal without its closing line says nothing: here /.orbitink is not taken for a
  // finished migration, so the old folder is not archived away as an older firmware's.
  FakeCard card;
  crossPointOnly(card);
  card.put("/.orbitink/migration.txt", "state=done\nversion=v\nconflicts=\n");
  card.put("/.orbitink/stray.bin", "x");
  const Report report = storage_migration::migrate(card, "v");
  EXPECT_EQ(report.outcome, Outcome::Migrated);
  EXPECT_TRUE(report.partialSetAside);
  EXPECT_FALSE(report.legacyArchived);
  EXPECT_EQ(card.snapshot().at("/.orbitink/epub_1/book.bin"), "BOOK");
  EXPECT_EQ(card.damage(), "");
}

TEST(StorageMigration, JournalChecksumIsTheStandardCrc32) {
  EXPECT_EQ(referenceCrc32("123456789"), 0xCBF43926u);  // the CRC-32 check value
}

TEST(StorageMigration, ATornJournalIsNotTrusted) {
  // Full size and closing lines, but the start of the sector is not the record the CRC was
  // written for (a sector torn between an old and a new record): same as no journal.
  FakeCard card;
  crossPointOnly(card);
  storage_migration::migrate(card, "v");
  char journal[257] = {};
  ASSERT_EQ(card.readFile("/.orbitink/migration.txt", journal, 256), 256);
  std::string torn(journal, 256);
  ASSERT_EQ(torn.rfind("state=done\n", 0), 0u);
  // The first bytes of another record over this one: still a readable "done" record.
  torn.replace(0, 20, "state=done\nversion=w");
  ASSERT_EQ(torn.size(), 256u);
  card.put("/.orbitink/migration.txt", torn);
  card.put("/.crosspoint/epub_9/book.bin", "OLDER");  // as if an older firmware ran since
  const Report report = storage_migration::migrate(card, "v");
  // Not taken for done: /.orbitink is set aside as partial, not adopted over the old folder.
  EXPECT_TRUE(report.partialSetAside);
  EXPECT_FALSE(report.legacyArchived);
  EXPECT_EQ(card.snapshot().at("/.orbitink/epub_9/book.bin"), "OLDER");
  EXPECT_EQ(card.damage(), "");
}

}  // namespace

// BOOT-1: two boots that died inside the migration, then the error screen, then one try.
TEST(StorageMigrationBootAttempts, StopsAfterTwoUnfinishedMigrations) {
  storage_migration::BootAttempts attempts{0xDEADBEEF, 7};  // uninitialised RTC memory
  EXPECT_TRUE(attempts.begin());                            // boot 1: crashes inside the migration
  EXPECT_TRUE(attempts.begin());                            // boot 2: crashes again
  EXPECT_FALSE(attempts.begin());                           // boot 3: error screen, no third try
  EXPECT_TRUE(attempts.begin());                            // the reader restarts from the error screen: one more try
  attempts.finished();
  for (int boot = 0; boot < 5; ++boot) {  // migrations that return never pile up
    EXPECT_TRUE(attempts.begin());
    attempts.finished();
  }
}
