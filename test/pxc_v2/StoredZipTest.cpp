#include <ZipFile.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <vector>
#define CHECK(x)                                             \
  do {                                                       \
    if (!(x)) {                                              \
      fprintf(stderr, "Failed line %d: %s\n", __LINE__, #x); \
      exit(1);                                               \
    }                                                        \
  } while (0)
struct Output : Print {
  size_t count = 0, limit = 99999;
  size_t write(uint8_t) override {
    if (count == limit) return 0;
    ++count;
    return 1;
  }
};

// The ZIP specification (APPNOTE 4.3.16) lets a comment of up to 65,535 bytes follow the
// directory record; `zip -z` and some shops write one.
void checkComments(const std::vector<uint8_t>& plain) {
  for (const size_t length : {0u, 1u, 1002u, 1003u, 1023u, 1024u, 2048u, 65535u}) {
    std::vector<uint8_t> book = plain;
    const size_t record = book.size() - 22;
    book[record + 20] = static_cast<uint8_t>(length & 0xFF);
    book[record + 21] = static_cast<uint8_t>(length >> 8);
    // A comment may hold the record's own signature: it is not the record.
    for (size_t i = 0; i < length; ++i) book.push_back("PK\x05\x06~~~~~~~~~~~~~~~~~~"[i % 22]);
    Storage.put("comment.epub", book);
    Output out;
    CHECK(ZipFile("comment.epub").readStoredFileToStream("stored.pxc2", out));
    CHECK(out.count > 32);
  }
  Storage.put("cut.epub", std::vector<uint8_t>(plain.begin(), plain.end() - 1));
  Output out;
  CHECK(!ZipFile("cut.epub").readStoredFileToStream("stored.pxc2", out));
}

int main() {
  std::ifstream f(GOLDEN_DIR "/stored-vs-deflated.zip", std::ios::binary);
  CHECK(f.good());
  const std::vector<uint8_t> book{std::istreambuf_iterator<char>(f), {}};
  Storage.put("test.epub", book);
  checkComments(book);
  Output stored;
  CHECK(ZipFile("test.epub").readStoredFileToStream("stored.pxc2", stored));
  CHECK(stored.count > 32);
  Output deflated;
  CHECK(!ZipFile("test.epub").readStoredFileToStream("deflated.pxc2", deflated));
  CHECK(deflated.count == 0);
  CHECK(InflateStream::initCalls == 0);
  Output failed;
  failed.limit = 19;
  CHECK(!ZipFile("test.epub").readStoredFileToStream("stored.pxc2", failed));
  CHECK(!ZipFile("test.epub").readStoredFileToStream("absent.pxc2", failed));
  puts("Stored-only ZIP rejects deflated PXC2 without initializing an inflater");
}
