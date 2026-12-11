#include <DiagnosticsRing.h>
#include <DiagnosticsText.h>
#include <SyncLogEntry.h>
#include <gtest/gtest.h>

#include <cstring>
#include <string>

namespace {

std::string sanitize(const std::string& line) {
  diag::ParsedLine parsed;
  const bool structured = diag::parseLine(line.data(), line.size(), parsed);
  char out[384];
  const size_t length = diag::sanitizeLine(structured ? parsed.origin : nullptr, structured ? parsed.originLength : 0,
                                           line.data(), line.size(), out, sizeof(out));
  return std::string(out, length);
}

}  // namespace

TEST(DiagnosticsText, ParsesTheLoggerLineShape) {
  const std::string line = "[1234] [INF] [BookOrbit] Sync done\n";
  diag::ParsedLine parsed;
  ASSERT_TRUE(diag::parseLine(line.data(), line.size(), parsed));
  EXPECT_EQ(std::string(parsed.level, 3), "INF");
  EXPECT_EQ(std::string(parsed.origin, parsed.originLength), "BookOrbit");
  EXPECT_STREQ(parsed.message, "Sync done\n");
  EXPECT_FALSE(diag::parseLine("plain text\n", 11, parsed));
}

TEST(DiagnosticsText, CategorizesByOriginAndVcom) {
  EXPECT_EQ(diag::categorize("BookOrbit", "x"), diag::Category::Sync);
  EXPECT_EQ(diag::categorize("WIFI", "x"), diag::Category::Network);
  EXPECT_EQ(diag::categorize("BOOT", "x"), diag::Category::Boot);
  EXPECT_EQ(diag::categorize("EBP", "x"), diag::Category::Reader);
  EXPECT_EQ(diag::categorize("PERF", "x"), diag::Category::Perf);
  EXPECT_EQ(diag::categorize("DISP", "VCOM measured in 9300 ms"), diag::Category::Vcom);
  EXPECT_EQ(diag::categorize("UNKNOWN", "x"), diag::Category::System);
  EXPECT_EQ(diag::categorize(nullptr, nullptr), diag::Category::System);
  EXPECT_STREQ(diag::categoryCode(diag::Category::Sync), "SYNC");
}

TEST(DiagnosticsText, RemovesNetworkIdentities) {
  EXPECT_EQ(sanitize("[1] [INF] [WIFI] Connected to ssid=Maison Joel ip=192.168.1.20 rssi=-60\n"),
            "[1] [INF] [WIFI] Connected to ssid=<redacted> ip=<ip> rssi=-60\n");
  EXPECT_EQ(sanitize("[1] [INF] [HTTP] GET https://books.example.org/api/v1/koreader done\n"),
            "[1] [INF] [HTTP] GET https://<url> done\n");
  EXPECT_EQ(sanitize("[1] [DBG] [WIFI] Connected BSSID: a4:2b:b0:11:22:33, channel: 6\n"),
            "[1] [DBG] [WIFI] Connected BSSID: <redacted>, channel: 6\n");
  EXPECT_EQ(sanitize("[1] [INF] [X] peer 10.0.0.7 and aa-bb-cc-dd-ee-ff\n"), "[1] [INF] [X] peer <ip> and <mac>\n");
  EXPECT_EQ(sanitize("[1] [INF] [X] mail joel.pinto@example.com sent\n"), "[1] [INF] [X] mail <email> sent\n");
}

TEST(DiagnosticsText, RemovesBookAndDeviceIdentities) {
  EXPECT_EQ(sanitize("[1] [INF] [EBP] Opening /Books/Le Petit Prince.epub now\n"),
            "[1] [INF] [EBP] Opening <file>.epub now\n");
  EXPECT_EQ(sanitize("[1] [INF] [EBP] Cache /.crosspoint/epub_12ab/section.bin ok\n"),
            "[1] [INF] [EBP] Cache /.crosspoint/epub_12ab/section.bin ok\n");
  EXPECT_EQ(sanitize("[1] [INF] [SYNC] doc 0123456789abcdef0123456789ABCDEF matched\n"),
            "[1] [INF] [SYNC] doc <hash> matched\n");
  EXPECT_EQ(sanitize("[1] [INF] [SYNC] device crossink-a1b2c3d4e5f6 ok\n"),
            "[1] [INF] [SYNC] device crossink-<id> ok\n");
  EXPECT_EQ(sanitize("[1] [INF] [SYNC] GET /api/v1/stats/summary http=200\n"),
            "[1] [INF] [SYNC] GET /api/v1/stats/summary http=200\n");
}

TEST(DiagnosticsText, KeepsOnlyTheLeadInOfCredentialOrigins) {
  EXPECT_EQ(sanitize("[1] [ERR] [WCS] Skipping WiFi credential with unreadable password: Maison\n"),
            "[1] [ERR] [WCS] Skipping WiFi credential with unreadable password: <redacted>\n");
}

TEST(DiagnosticsText, NeverOverflowsAndKeepsTheNewline) {
  std::string line = "[1] [INF] [X] ";
  for (int i = 0; i < 80; ++i) line += "a@b.cd ";
  line += "\n";
  char out[64];
  diag::ParsedLine parsed;
  ASSERT_TRUE(diag::parseLine(line.data(), line.size(), parsed));
  const size_t length =
      diag::sanitizeLine(parsed.origin, parsed.originLength, line.data(), line.size(), out, sizeof(out));
  EXPECT_LE(length, sizeof(out) - 1);
  EXPECT_EQ(out[length - 1], '\n');
  EXPECT_EQ(out[length], '\0');
}

TEST(DiagnosticsRing, KeepsWholeLinesInOrderAcrossTheWrap) {
  uint8_t storage[32];
  diag::LineRing ring;
  ring.attach(storage, sizeof(storage));
  ASSERT_TRUE(ring.push("first line\n", 11));
  ASSERT_TRUE(ring.push("second\n", 7));
  char out[32];
  ASSERT_EQ(ring.popLines(out, 12), 11u);
  EXPECT_EQ(std::string(out, 11), "first line\n");
  ASSERT_TRUE(ring.push("third line!\n", 12));  // wraps
  ASSERT_TRUE(ring.push("cut", 3, true));
  const size_t taken = ring.popLines(out, sizeof(out));
  EXPECT_EQ(std::string(out, taken), "second\nthird line!\ncut\n");
  EXPECT_EQ(ring.used(), 0u);
}

TEST(DiagnosticsRing, DropsAndCountsWhatDoesNotFit) {
  uint8_t storage[16];
  diag::LineRing ring;
  ring.attach(storage, sizeof(storage));
  EXPECT_TRUE(ring.push("0123456789\n", 11));
  EXPECT_FALSE(ring.push("too long\n", 9));
  EXPECT_EQ(ring.dropped(), 1u);
  EXPECT_EQ(ring.used(), 11u);
  diag::LineRing detached;
  EXPECT_FALSE(detached.push("x\n", 2));
}

TEST(SyncLogEntry, ReadsTheRecordedLineShape) {
  SyncLogEntry entry;
  ASSERT_TRUE(
      SyncLogEntry::parse("utc=1796986834 uptime_ms=12034 PUT /api/v1/progress/batch http=200 result=ok\n", entry));
  EXPECT_EQ(entry.utc, 1796986834);
  EXPECT_EQ(entry.uptimeMs, 12034u);
  EXPECT_STREQ(entry.method, "PUT");
  EXPECT_STREQ(entry.route, "/api/v1/progress/batch");
  EXPECT_EQ(entry.http, 200);
  EXPECT_STREQ(entry.result, "ok");
  EXPECT_TRUE(entry.clockKnown());

  ASSERT_TRUE(SyncLogEntry::parse("utc=0 uptime_ms=5 GET /users/auth http=-1 result=connection-failed", entry));
  EXPECT_FALSE(entry.clockKnown());
  EXPECT_EQ(entry.http, -1);
  EXPECT_STREQ(entry.result, "connection-failed");
}

TEST(SyncLogEntry, RejectsOtherShapes) {
  SyncLogEntry entry;
  EXPECT_FALSE(SyncLogEntry::parse("utc=12 uptime_ms=5 GET", entry));
  EXPECT_FALSE(SyncLogEntry::parse("", entry));
  EXPECT_EQ(entry.route[0], '\0');
}
