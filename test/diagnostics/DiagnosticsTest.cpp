#include <BookOrbitServerInfo.h>
#include <DiagnosticsRing.h>
#include <DiagnosticsText.h>
#include <PowerSummary.h>
#include <SettingsBackupFormat.h>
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
  EXPECT_EQ(sanitize("[1] [INF] [WIFI] Connected to ssid=Maison Alice ip=192.168.1.20 rssi=-60\n"),
            "[1] [INF] [WIFI] Connected to ssid=<redacted> ip=<ip> rssi=-60\n");
  EXPECT_EQ(sanitize("[1] [INF] [HTTP] GET https://books.example.org/api/v1/koreader done\n"),
            "[1] [INF] [HTTP] GET https://<url> done\n");
  EXPECT_EQ(sanitize("[1] [DBG] [WIFI] Connected BSSID: a4:2b:b0:11:22:33, channel: 6\n"),
            "[1] [DBG] [WIFI] Connected BSSID: <redacted>, channel: 6\n");
  EXPECT_EQ(sanitize("[1] [INF] [X] peer 10.0.0.7 and aa-bb-cc-dd-ee-ff\n"), "[1] [INF] [X] peer <ip> and <mac>\n");
  EXPECT_EQ(sanitize("[1] [INF] [X] mail alice@example.com sent\n"), "[1] [INF] [X] mail <email> sent\n");
}

// Lines of the A4 logs of 27/12/2026: the names came without a key and stayed in the export.
TEST(DiagnosticsText, RemovesNamesWrittenWithoutAKey) {
  const std::string wifi = "NETW [1] [INF] [WIFI] ";
  EXPECT_EQ(sanitize(wifi + "Joining saved network Maison Alice in the background\n"), wifi + "Joining <redacted>\n");
  EXPECT_EQ(sanitize(wifi + "Joined Maison (5 GHz) (rssi=-65)\n"), wifi + "Joined <redacted> (rssi=-65)\n");
  EXPECT_EQ(sanitize(wifi + "Stopped joining Maison: Alice after 562ms\n"), wifi + "Stopped joining <redacted>\n");
  EXPECT_EQ(sanitize(wifi + "Could not join Maison (status=1, 900ms)\n"),
            wifi + "Could not join <redacted> (status=1, 900ms)\n");
  EXPECT_EQ(sanitize(wifi + "Failed to set station mode: ssid=Maison\n"),
            wifi + "Failed to set station mode: ssid=<redacted>\n");

  const std::string noNetwork = wifi + "No saved network reached (9 visible)\n";
  EXPECT_EQ(sanitize(noNetwork), noNetwork);

  const std::string http = "NETW [1] [INF] [HTTP] ";
  EXPECT_EQ(sanitize(http + "New TLS connection to books.example.org: first byte 12 ms, one request\n"),
            http + "New TLS connection to <redacted>: first byte 12 ms, one request\n");
  EXPECT_EQ(sanitize(http + "Rejected HTTPS downgrade: host=books.example.org\n"),
            http + "Rejected HTTPS downgrade: host=<redacted>\n");
  const std::string publicHost = http + "New TLS connection to api.github.com: first byte 12 ms\n";
  EXPECT_EQ(sanitize(publicHost), publicHost);
}

TEST(DiagnosticsText, RemovesBookAndDeviceIdentities) {
  EXPECT_EQ(sanitize("[1] [INF] [EBP] Opening /Books/Le Petit Prince.epub now\n"),
            "[1] [INF] [EBP] Opening <file>.epub now\n");
  EXPECT_EQ(sanitize("[1] [INF] [EBP] Cache /.orbitink/epub_12ab/section.bin ok\n"),
            "[1] [INF] [EBP] Cache /.orbitink/epub_12ab/section.bin ok\n");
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

TEST(SyncLogEntry, ReadsATailNewestFirst) {
  // A tail cut mid-line, as read from the end of the log, with a blank line.
  char tail[] =
      "ptime_ms=1 GET /users/auth http=200 result=ok\n"
      "utc=1796986800 uptime_ms=100 GET /api/v1/progress/changes http=200 result=ok\n"
      "\n"
      "utc=1796986834 uptime_ms=200 PUT /api/v1/progress/batch http=-1 result=connection-failed\n"
      "utc=1796986900 uptime_ms=300 STATS sync http=0 result=complete\n";
  SyncLogEntry entries[4];
  const size_t length = sizeof(tail) - 1;
  ASSERT_EQ(SyncLogEntry::parseTailNewestFirst(tail, length, entries, 4), 3);
  EXPECT_STREQ(entries[0].method, "STATS");
  EXPECT_STREQ(entries[1].result, "connection-failed");
  EXPECT_STREQ(entries[2].route, "/api/v1/progress/changes");
}

TEST(SyncLogEntry, TailStopsAtTheRequestedCount) {
  char tail[] =
      "utc=1796986800 uptime_ms=100 GET /users/auth http=200 result=ok\n"
      "utc=1796986834 uptime_ms=200 PUT /api/v1/progress/batch http=200 result=ok";
  SyncLogEntry entries[1];
  ASSERT_EQ(SyncLogEntry::parseTailNewestFirst(tail, sizeof(tail) - 1, entries, 1), 1);
  EXPECT_STREQ(entries[0].route, "/api/v1/progress/batch");
  char empty[] = "";
  EXPECT_EQ(SyncLogEntry::parseTailNewestFirst(empty, 0, entries, 1), 0);
}

TEST(PowerSummary, ParsesMinuteTimestamps) {
  EXPECT_EQ(PowerSummary::parseMinutes("1970-01-01T00:01", 16), 1);
  EXPECT_EQ(PowerSummary::parseMinutes("2026-12-11T10:00", 16) - PowerSummary::parseMinutes("2026-12-10T10:00", 16),
            1440);
  EXPECT_EQ(PowerSummary::parseMinutes("2024-03-01T00:00", 16) - PowerSummary::parseMinutes("2024-02-28T00:00", 16),
            2 * 1440);  // leap day
  EXPECT_EQ(PowerSummary::parseMinutes("", 0), -1);
  EXPECT_EQ(PowerSummary::parseMinutes("2026-13-01T00:00", 16), -1);
}

TEST(PowerSummary, SeparatesAwakeAndSleepDrain) {
  PowerSummary summary;
  summary.addLine("timestamp,uptime_ms,soc,mv,charging,event,version");
  // Two hours awake losing 8 points, a day asleep losing 2, an hour awake losing 4.
  summary.addLine("2026-12-10T08:00,1200,90,4100,0,wake,0.1.0");
  summary.addLine("2026-12-10T10:00,7201200,82,4000,0,sleep,0.1.0");
  summary.addLine("2026-12-11T10:00,900,80,3990,0,wake,0.1.0");
  summary.addLine("2026-12-11T11:00,3600900,76,3950,0,sleep,0.1.0");
  EXPECT_EQ(summary.wakes(), 2u);
  EXPECT_EQ(summary.awakeSeconds(), 3u * 3600);
  EXPECT_EQ(summary.awakeTenthsPerHour(), 40);  // 12 points over 3 h
  EXPECT_EQ(summary.sleepMinutes(), 1440u);
  EXPECT_EQ(summary.sleepTenthsPerDay(), 20);
}

TEST(PowerSummary, SkipsChargingAndUnknownIntervals) {
  PowerSummary summary;
  summary.addLine("2026-12-10T08:00,1000,50,3800,1,wake,0.1.0");  // charging
  summary.addLine("2026-12-10T09:00,3601000,60,3900,1,sleep,0.1.0");
  summary.addLine(",500,60,3900,0,wake,0.1.0");  // clock not set: the sleep before is unknown
  summary.addLine("2026-12-10T10:00,600500,59,3890,0,sleep,0.1.0");
  summary.addLine("2026-12-10T12:00,800,,,0,wake,0.1.0");  // level unknown
  summary.addLine("garbage");
  EXPECT_EQ(summary.awakeSeconds(), 600u);
  EXPECT_EQ(summary.sleepMinutes(), 0u);
  EXPECT_EQ(summary.awakeTenthsPerHour(), -1);  // under an hour: not enough to say
  EXPECT_EQ(summary.sleepTenthsPerDay(), -1);
}

TEST(BookOrbitServerInfo, RoundTripsTheLineAndKeepsSpacesInTheVersion) {
  BookOrbitServerInfo::Info info;
  info.checked = true;
  info.checkedUtc = 1765450000;
  info.hasVersionRoute = true;
  info.sidecarState = true;
  info.capabilityCount = 10;
  BookOrbitServerInfo::setVersion(info, "Local build");
  BookOrbitServerInfo::setPlugin(info, "2.7.0");
  char line[BookOrbitServerInfo::LINE_CAPACITY];
  ASSERT_GT(BookOrbitServerInfo::format(info, line, sizeof(line)), 0u);
  EXPECT_STREQ(line, "utc=1765450000 route=1 caps=10 sidecar=1 plugin=2.7.0 version=Local build\n");
  BookOrbitServerInfo::Info back;
  ASSERT_TRUE(BookOrbitServerInfo::parse(line, back));
  EXPECT_STREQ(back.version, "Local build");
  EXPECT_STREQ(back.plugin, "2.7.0");
  EXPECT_EQ(back.capabilityCount, 10);
  EXPECT_EQ(back.checkedUtc, 1765450000);
  EXPECT_EQ(BookOrbitServerInfo::verdict(back), BookOrbitServerInfo::Verdict::Compatible);
}

TEST(BookOrbitServerInfo, GradesWhatTheServerSaid) {
  BookOrbitServerInfo::Info info;
  EXPECT_EQ(BookOrbitServerInfo::verdict(info), BookOrbitServerInfo::Verdict::NotChecked);
  ASSERT_TRUE(BookOrbitServerInfo::parse("utc=0 route=0 caps=0 sidecar=0 version=\n", info));
  EXPECT_EQ(BookOrbitServerInfo::verdict(info), BookOrbitServerInfo::Verdict::NoVersionRoute);
  ASSERT_TRUE(BookOrbitServerInfo::parse("utc=5 route=1 caps=7 sidecar=0 version=v3.4.2", info));
  EXPECT_EQ(BookOrbitServerInfo::verdict(info), BookOrbitServerInfo::Verdict::Partial);
  EXPECT_STREQ(info.version, "v3.4.2");
  EXPECT_STREQ(info.plugin, "");  // a line written before the plugin field
}

TEST(BookOrbitServerInfo, KeepsOnlyAPluginVersionMadeOfDigitsAndDots) {
  BookOrbitServerInfo::Info info;
  ASSERT_TRUE(BookOrbitServerInfo::parse("utc=5 route=1 caps=7 sidecar=1 plugin=unknown version=v3.4.2", info));
  EXPECT_STREQ(info.plugin, "");
  ASSERT_TRUE(BookOrbitServerInfo::parse("utc=5 route=1 caps=7 sidecar=1 plugin= version=x plugin=2.7.0", info));
  EXPECT_STREQ(info.plugin, "");
  EXPECT_STREQ(info.version, "x plugin=2.7.0");
  BookOrbitServerInfo::setPlugin(info, "999.999.9999");
  EXPECT_STREQ(info.plugin, "");
  BookOrbitServerInfo::setPlugin(info, "999.999.999");
  EXPECT_STREQ(info.plugin, "999.999.999");
  char line[BookOrbitServerInfo::LINE_CAPACITY];
  info.checkedUtc = INT64_MIN;
  info.capabilityCount = 255;
  BookOrbitServerInfo::setVersion(info, "0123456789012345678901234567890123456789");
  EXPECT_GT(BookOrbitServerInfo::format(info, line, sizeof(line)), 0u);
}

TEST(BookOrbitServerInfo, RejectsOtherShapesAndCleansTheVersion) {
  BookOrbitServerInfo::Info info;
  EXPECT_FALSE(BookOrbitServerInfo::parse("", info));
  EXPECT_FALSE(BookOrbitServerInfo::parse("route=1 caps=1 sidecar=1 version=x", info));
  EXPECT_FALSE(BookOrbitServerInfo::parse("utc=1 route=2 caps=1 sidecar=1 version=x", info));
  EXPECT_FALSE(info.checked);
  BookOrbitServerInfo::setVersion(info, "v1\x01\xc3\xa9-0123456789012345678901234567890123456789");
  EXPECT_EQ(std::strlen(info.version), BookOrbitServerInfo::VERSION_CAPACITY - 1);
  EXPECT_EQ(std::strncmp(info.version, "v1-", 3), 0);
}

TEST(SettingsBackupFormat, RoundTripsTheManifest) {
  SettingsBackupFormat::Manifest manifest;
  snprintf(manifest.version, sizeof(manifest.version), "%s", "0.1.0-alpha.1");
  manifest.utc = 1765450000;
  manifest.reason = SettingsBackupFormat::Reason::Update;
  manifest.files = 6;
  char text[192];
  ASSERT_GT(SettingsBackupFormat::format(manifest, text, sizeof(text)), 0u);
  EXPECT_STREQ(text, "version=0.1.0-alpha.1\nutc=1765450000\nreason=update\nfiles=6\n");
  SettingsBackupFormat::Manifest back;
  ASSERT_TRUE(SettingsBackupFormat::parse(text, back));
  EXPECT_STREQ(back.version, "0.1.0-alpha.1");
  EXPECT_EQ(back.utc, 1765450000);
  EXPECT_EQ(back.reason, SettingsBackupFormat::Reason::Update);
  EXPECT_EQ(back.files, 6);
}

TEST(SettingsBackupFormat, RefusesIncompleteManifests) {
  SettingsBackupFormat::Manifest manifest;
  EXPECT_FALSE(SettingsBackupFormat::parse("", manifest));
  EXPECT_FALSE(SettingsBackupFormat::parse("version=1\nutc=0\nfiles=1\n", manifest));
  EXPECT_FALSE(SettingsBackupFormat::parse("version=1\nutc=0\nreason=later\nfiles=1\n", manifest));
  // Keys in any order, Windows line ends tolerated.
  ASSERT_TRUE(SettingsBackupFormat::parse("files=2\r\nreason=restore\r\nutc=0\r\nversion=x\r\n", manifest));
  EXPECT_EQ(manifest.reason, SettingsBackupFormat::Reason::Restore);
  EXPECT_STREQ(manifest.version, "x");
}

TEST(SettingsBackupFormat, ReadsOnlyBackupFolderNames) {
  unsigned number = 0;
  EXPECT_TRUE(SettingsBackupFormat::folderNumber("settings-12", number));
  EXPECT_EQ(number, 12u);
  EXPECT_FALSE(SettingsBackupFormat::folderNumber("settings-", number));
  EXPECT_FALSE(SettingsBackupFormat::folderNumber("settings-1a", number));
  EXPECT_FALSE(SettingsBackupFormat::folderNumber("stats-3", number));
}
