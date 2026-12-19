#include <ZipFile.h>
#include <esp_heap_caps.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <vector>

namespace {
struct Sink : Print {
  std::vector<uint8_t> bytes;
  size_t limit = SIZE_MAX;
  size_t write(uint8_t b) override {
    if (bytes.size() == limit) return 0;
    bytes.push_back(b);
    return 1;
  }
};

class ZipStreamTest : public testing::Test {
 protected:
  void SetUp() override {
    fakeheap::reset(false);
    Storage.reset();
    std::ifstream f(ZIP_SAMPLE_DIR "/stored-vs-deflated.zip", std::ios::binary);
    ASSERT_TRUE(f.good());
    Storage.put("book", {std::istreambuf_iterator<char>(f), {}});
    ASSERT_TRUE(ZipFile("book").readStoredFileToStream("stored.pxc2", reference));
    ASSERT_EQ(reference.bytes.size(), 2139u);
  }
  void TearDown() override {
    EXPECT_TRUE(fakeheap::live.empty());
    fakeheap::reset();
  }
  Sink reference;
};

TEST_F(ZipStreamTest, StreamsAcrossChunkBoundary) {
  for (size_t chunk : {17, 2138, 2139, 2140, 8192}) {
    Sink sink;
    ASSERT_TRUE(ZipFile("book").readFileToStream("deflated.pxc2", sink, chunk));
    EXPECT_EQ(sink.bytes, reference.bytes);
  }
}

TEST_F(ZipStreamTest, SmallEntryNeedsOnlyInflaterState) {
  const auto attempts = fakeheap::internal.attempts;
  Sink sink;
  ASSERT_TRUE(ZipFile("book").readFileToStream("deflated.pxc2", sink, 8192));
  EXPECT_EQ(sink.bytes, reference.bytes);
  EXPECT_EQ(fakeheap::internal.attempts - attempts, 1u);
}

TEST_F(ZipStreamTest, RejectsTruncatedInputAndIncorrectDeclaredLengths) {
  const auto original = Storage.bytes("book");
  // The last central record in the fixture describes deflated.pxc2.
  const std::string name = "deflated.pxc2";
  const auto it = std::find_end(original.begin(), original.end(), name.begin(), name.end());
  ASSERT_NE(it, original.end());
  ASSERT_GE(it - original.begin(), 46);
  const size_t record = it - original.begin() - 46;
  ASSERT_EQ(original[record], 'P');
  for (int field : {20, 24}) {
    auto bytes = original;
    --bytes[record + field];
    Storage.put("bad", bytes);
    Sink sink;
    EXPECT_FALSE(ZipFile("bad").readFileToStream(name.c_str(), sink, 8192));
  }
}

TEST_F(ZipStreamTest, ShortWriteRespectsEarlyStop) {
  for (bool early : {false, true}) {
    Sink sink;
    sink.limit = 10;
    EXPECT_EQ(ZipFile("book").readFileToStream("deflated.pxc2", sink, 8192, early), early);
    EXPECT_EQ(sink.bytes.size(), 10u);
  }
}

TEST_F(ZipStreamTest, CooperativeReaderRespectsSmallBudgets) {
  for (const char* name : {"stored.pxc2", "deflated.pxc2"}) {
    auto reader = ZipFile("book").openFileStream(name, 8192);
    ASSERT_TRUE(reader);
    Sink sink;
    ZipStreamStatus status;
    do {
      const auto before = sink.bytes.size();
      status = reader->pump(sink, 37);
      ASSERT_NE(status, ZipStreamStatus::Error);
      ASSERT_LE(sink.bytes.size() - before, 37u);
      ASSERT_TRUE(status == ZipStreamStatus::Done || sink.bytes.size() > before);
    } while (status == ZipStreamStatus::More);
    EXPECT_EQ(sink.bytes, reference.bytes);
  }
}
}  // namespace
