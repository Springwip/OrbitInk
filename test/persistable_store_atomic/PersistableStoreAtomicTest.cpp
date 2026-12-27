#include <HalStorage.h>
#include <PersistableStore.h>
#include <gtest/gtest.h>

namespace {
constexpr char STORE_PATH[] = "/.orbitink/recent.json";

JsonDocument documentWithPath(const char* path) {
  JsonDocument doc;
  doc["books"][0]["path"] = path;
  return doc;
}

const char* firstPath(const JsonDocument& doc) { return doc["books"][0]["path"] | ""; }
}  // namespace

class PersistableStoreAtomicTest : public testing::Test {
 protected:
  void SetUp() override {
    // The store remembers files it could not load for the whole run. A read that succeeds
    // forgets them, so an earlier test cannot block this one's saves.
    Storage.reset();
    Storage.put(STORE_PATH, R"({"books":[]})");
    JsonDocument loaded;
    ASSERT_TRUE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
    Storage.reset();
  }
};

TEST_F(PersistableStoreAtomicTest, RestoresOriginalWhenReplacementRenameFails) {
  ASSERT_TRUE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath("/old.epub")));
  Storage.failNextRenameFrom(std::string(STORE_PATH) + ".tmp");

  EXPECT_FALSE(PersistableStoreBase::writeDocToFileAtomically(STORE_PATH, documentWithPath("/new.epub")));

  JsonDocument loaded;
  ASSERT_TRUE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_STREQ(firstPath(loaded), "/old.epub");
  EXPECT_FALSE(Storage.exists((std::string(STORE_PATH) + ".tmp").c_str()));
  EXPECT_FALSE(Storage.exists((std::string(STORE_PATH) + ".bak").c_str()));
}

TEST_F(PersistableStoreAtomicTest, RecoversBackupAfterInterruptedReplacement) {
  Storage.put(std::string(STORE_PATH) + ".bak", R"({"books":[{"path":"/old.epub"}]})");

  JsonDocument loaded;
  ASSERT_TRUE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_STREQ(firstPath(loaded), "/old.epub");
  EXPECT_TRUE(Storage.exists(STORE_PATH));
  EXPECT_FALSE(Storage.exists((std::string(STORE_PATH) + ".bak").c_str()));
}

TEST_F(PersistableStoreAtomicTest, ReplacesStoreAndRemovesTemporaryFiles) {
  ASSERT_TRUE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath("/old.epub")));
  ASSERT_TRUE(PersistableStoreBase::writeDocToFileAtomically(STORE_PATH, documentWithPath("/new.epub")));

  JsonDocument loaded;
  ASSERT_TRUE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_STREQ(firstPath(loaded), "/new.epub");
  EXPECT_FALSE(Storage.exists((std::string(STORE_PATH) + ".tmp").c_str()));
  EXPECT_FALSE(Storage.exists((std::string(STORE_PATH) + ".bak").c_str()));
}

TEST_F(PersistableStoreAtomicTest, WritesTheDocumentInBlocks) {
  const std::string longPath = "/" + std::string(4000, 'a') + ".epub";
  HalFile::writeCalls = 0;
  ASSERT_TRUE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath(longPath.c_str())));
  EXPECT_LE(HalFile::writeCalls, 20u);

  JsonDocument loaded;
  ASSERT_TRUE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_EQ(firstPath(loaded), longPath);
}

TEST_F(PersistableStoreAtomicTest, ShortWriteKeepsThePreviousStore) {
  ASSERT_TRUE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath("/old.epub")));
  // Shorter than one block, then several blocks: the loss shows only when the block is written.
  for (const size_t length : {size_t{10}, size_t{4000}}) {
    Storage.shortWrite = true;
    EXPECT_FALSE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath(std::string(length, 'n').c_str())));
    Storage.shortWrite = false;
    JsonDocument loaded;
    ASSERT_TRUE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
    EXPECT_STREQ(firstPath(loaded), "/old.epub");
  }
}

TEST_F(PersistableStoreAtomicTest, UsesBoundedBulkReadAtLegacySizeLimit) {
  std::string json = R"({"books":[{"path":"/old.epub"}]})";
  json.resize(50000, ' ');
  Storage.put(STORE_PATH, json);
  JsonDocument loaded;
  ASSERT_TRUE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_STREQ(firstPath(loaded), "/old.epub");
  EXPECT_EQ(Storage.bulkReadAttempts, 1U);
  EXPECT_EQ(Storage.lastReadCap, 50000U);
  EXPECT_EQ(Storage.lastReadPath, STORE_PATH);
}

TEST_F(PersistableStoreAtomicTest, RejectsOversizeRatherThanParsingValidPrefix) {
  std::string json = R"({"books":[{"path":"/old.epub"}]})";
  json.resize(50001, ' ');
  Storage.put(STORE_PATH, json);
  JsonDocument loaded;
  EXPECT_FALSE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_TRUE(loaded.isNull());
}

TEST_F(PersistableStoreAtomicTest, FailedBulkReadIsNotParsedEvenIfOutputIsValid) {
  Storage.put(STORE_PATH, R"({"books":[{"path":"/partial.epub"}]})");
  Storage.failNextBulkRead(3);
  JsonDocument loaded;
  EXPECT_FALSE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_TRUE(loaded.isNull());
}

TEST_F(PersistableStoreAtomicTest, OneFailedReadIsRetried) {
  Storage.put(STORE_PATH, R"({"books":[{"path":"/old.epub"}]})");
  Storage.failNextBulkRead();
  JsonDocument loaded;
  ASSERT_TRUE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_STREQ(firstPath(loaded), "/old.epub");
  EXPECT_TRUE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath("/new.epub")));
}

TEST_F(PersistableStoreAtomicTest, UnreadableStoreIsNeverReplacedUntilItIsRead) {
  const std::string original = R"({"books":[{"path":"/old.epub"}]})";
  Storage.put(STORE_PATH, original);
  Storage.failNextBulkRead(3);
  JsonDocument loaded;
  ASSERT_FALSE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));

  // The card answers again, but the store still holds its defaults.
  EXPECT_FALSE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath("/default.epub")));
  EXPECT_FALSE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath("/default.epub")));
  EXPECT_EQ(Storage.readFile(STORE_PATH), original);

  ASSERT_TRUE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_STREQ(firstPath(loaded), "/old.epub");
  EXPECT_TRUE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath("/new.epub")));
}

TEST_F(PersistableStoreAtomicTest, DeletedUnreadableStoreCanBeSavedAgain) {
  Storage.put(STORE_PATH, R"({"books":[]})");
  Storage.failNextBulkRead(3);
  JsonDocument loaded;
  ASSERT_FALSE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  ASSERT_TRUE(Storage.remove(STORE_PATH));
  EXPECT_TRUE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath("/new.epub")));
}

TEST_F(PersistableStoreAtomicTest, DamagedStoreIsKeptBesideTheNewOne) {
  const std::string kept = std::string(STORE_PATH) + ".damaged";
  Storage.put(kept, "older damage");
  Storage.put(STORE_PATH, R"({"books":[)");
  JsonDocument loaded;
  ASSERT_FALSE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_TRUE(Storage.exists(STORE_PATH)) << "nothing moves before a save";

  Storage.failNextRenameFrom(STORE_PATH);
  EXPECT_FALSE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath("/new.epub")));
  EXPECT_EQ(Storage.readFile(STORE_PATH), R"({"books":[)");

  ASSERT_TRUE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath("/new.epub")));
  EXPECT_EQ(Storage.readFile(kept.c_str()), R"({"books":[)");
  ASSERT_TRUE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_STREQ(firstPath(loaded), "/new.epub");
}

TEST_F(PersistableStoreAtomicTest, DocumentTooLargeToReadBackIsNotSaved) {
  ASSERT_TRUE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath("/old.epub")));
  const std::string longPath(50001, 'a');
  EXPECT_FALSE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath(longPath.c_str())));
  JsonDocument loaded;
  ASSERT_TRUE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_STREQ(firstPath(loaded), "/old.epub");
}

TEST_F(PersistableStoreAtomicTest, ReadsBackupDirectlyWhenRestoreRenameFails) {
  const std::string backup = std::string(STORE_PATH) + ".bak";
  Storage.put(backup, R"({"books":[{"path":"/old.epub"}]})");
  Storage.failNextRenameFrom(backup);
  JsonDocument loaded;
  ASSERT_TRUE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_STREQ(firstPath(loaded), "/old.epub");
  EXPECT_EQ(Storage.lastReadPath, backup);
  EXPECT_TRUE(Storage.exists(backup.c_str()));
  EXPECT_FALSE(Storage.exists(STORE_PATH));
}

TEST_F(PersistableStoreAtomicTest, RejectsMissingEmptyAndMalformedDocuments) {
  JsonDocument loaded;
  EXPECT_FALSE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_EQ(Storage.bulkReadAttempts, 0U);
  Storage.put(STORE_PATH, "");
  EXPECT_FALSE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  Storage.put(STORE_PATH, R"({"books":[)");
  EXPECT_FALSE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
}

TEST_F(PersistableStoreAtomicTest, RecoversLegacyTemporaryWhenPrimaryAndBackupAreMissing) {
  const std::string temporary = std::string(STORE_PATH) + ".tmp";
  Storage.put(temporary, R"({"books":[{"path":"/legacy.epub"}]})");

  JsonDocument loaded;
  ASSERT_TRUE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_STREQ(firstPath(loaded), "/legacy.epub");
  EXPECT_TRUE(Storage.exists(STORE_PATH));
  EXPECT_FALSE(Storage.exists(temporary.c_str()));
}

TEST_F(PersistableStoreAtomicTest, FirstSavePreservesValidLegacyTemporaryBeforeReplacingIt) {
  const std::string temporary = std::string(STORE_PATH) + ".tmp";
  Storage.put(temporary, R"({"books":[{"path":"/legacy.epub"}]})");

  ASSERT_TRUE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath("/new.epub")));

  JsonDocument loaded;
  ASSERT_TRUE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_STREQ(firstPath(loaded), "/new.epub");
  EXPECT_FALSE(Storage.exists(temporary.c_str()));
  EXPECT_FALSE(Storage.exists((std::string(STORE_PATH) + ".bak").c_str()));
}

TEST_F(PersistableStoreAtomicTest, TornFirstSaveCanBeDiscardedAndRetried) {
  const std::string temporary = std::string(STORE_PATH) + ".tmp";
  Storage.put(temporary, R"({"books":[)");

  ASSERT_TRUE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath("/retry.epub")));

  JsonDocument loaded;
  ASSERT_TRUE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_STREQ(firstPath(loaded), "/retry.epub");
  EXPECT_FALSE(Storage.exists(temporary.c_str()));
}

TEST_F(PersistableStoreAtomicTest, UnreadableOrphanIsRetainedAndBlocksOverwrite) {
  const std::string temporary = std::string(STORE_PATH) + ".tmp";
  const std::string orphan = R"({"books":[{"path":"/possibly-valid.epub"}]})";
  Storage.put(temporary, orphan);
  Storage.failNextBulkRead();

  EXPECT_FALSE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath("/new.epub")));
  EXPECT_EQ(Storage.readFile(temporary.c_str()), orphan);
  EXPECT_FALSE(Storage.exists(STORE_PATH));
  EXPECT_TRUE(PersistableStoreBase::hasStoreFile(STORE_PATH));

  Storage.failNextBulkRead();
  JsonDocument loaded;
  EXPECT_FALSE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_EQ(Storage.readFile(temporary.c_str()), orphan);
}

TEST_F(PersistableStoreAtomicTest, ReadsValidTemporaryIfPromotionRenameFails) {
  const std::string temporary = std::string(STORE_PATH) + ".tmp";
  Storage.put(temporary, R"({"books":[{"path":"/legacy.epub"}]})");
  Storage.failNextRenameFrom(temporary);

  JsonDocument loaded;
  ASSERT_TRUE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_STREQ(firstPath(loaded), "/legacy.epub");
  EXPECT_EQ(Storage.lastReadPath, temporary);
  EXPECT_TRUE(PersistableStoreBase::hasStoreFile(STORE_PATH));
}

TEST_F(PersistableStoreAtomicTest, MalformedOrphanIsRetainedAndBlocksOverwrite) {
  const std::string temporary = std::string(STORE_PATH) + ".tmp";
  const std::string orphan = R"({broken})";
  Storage.put(temporary, orphan);

  EXPECT_FALSE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath("/new.epub")));
  EXPECT_EQ(Storage.readFile(temporary.c_str()), orphan);
  EXPECT_FALSE(Storage.exists(STORE_PATH));
}

TEST_F(PersistableStoreAtomicTest, OrphanMustContainOneCompleteStoreDocument) {
  const std::string temporary = std::string(STORE_PATH) + ".tmp";
  const std::string trailingGarbage = R"({"books":[]} trailing)";
  Storage.put(temporary, trailingGarbage);

  EXPECT_FALSE(PersistableStoreBase::writeDocToFile(STORE_PATH, documentWithPath("/new.epub")));
  EXPECT_EQ(Storage.readFile(temporary.c_str()), trailingGarbage);

  Storage.reset();
  Storage.put(temporary, "[]");
  JsonDocument loaded;
  ASSERT_TRUE(PersistableStoreBase::readDocFromFile(STORE_PATH, loaded));
  EXPECT_TRUE(loaded.is<JsonArray>());
}
