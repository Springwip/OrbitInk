#include <HalStorage.h>
#include <SecureHttpClient.h>
#include <WiFi.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "CrossPointSettings.h"
#include "WifiCredentialStore.h"
#include "util/PluginEventOutbox.h"
#include "util/PluginEvents.h"
#include "util/PluginHttp.h"
#include "util/PluginLocations.h"

uint32_t millis() { return freeink::fakeNow; }
void delay(uint32_t ms) { freeink::fakeNow += ms; }

namespace PluginLocations {
std::vector<Entry> entries;
// What the next scan reports: false = a root or folder listing failed.
bool scanComplete = true;
size_t scans = 0;
bool scanPlugins(std::vector<Entry>& out) {
  ++scans;
  out = entries;
  return scanComplete;
}
std::string findPluginDir(const char*) { return {}; }
}  // namespace PluginLocations

namespace PluginEventOutbox {
// Cases seed fixed outbox bytes to verify event IDs and order. Appends have
// dedicated coverage in PluginEventOutboxTest.
bool append(const char*, const char*, size_t) { return false; }
}  // namespace PluginEventOutbox

namespace {
using freeink::SecureHttpClient;
const std::string oneSleep = "{\"e\":\"sleep.enter\",\"id\":\"sleep1\",\"ts\":1}\n";
const std::string twoSleep = "{\"e\":\"sleep.enter\",\"id\":\"sleep2\",\"ts\":2}\n";
const std::string oneConnect = "{\"e\":\"reader.exit\",\"id\":\"exit1\",\"ts\":1}\n";
const std::string twoConnect = "{\"e\":\"reader.exit\",\"id\":\"exit2\",\"ts\":2}\n";
const std::string nonConnect = "{\"e\":\"reader.open\",\"id\":\"open1\",\"ts\":1}\n";
const std::string manifest = R"({
  "events": {
    "sleep.enter":{"request":{"url":"https://example.test/{event.id}"}},
    "reader.exit":{"connect":true,"request":{"url":"https://example.test/{event.id}"}},
    "reader.open":{"request":{"url":"https://example.test/{event.id}"}}
  }
})";
const std::string grant = R"({
  "token":{"file":"token.json"},
  "auth":{"type":"password","request":{"url":"https://example.test/auth"}},
  "events":{
    "sleep.enter":{"request":{"url":"https://example.test/{event.id}"}},
    "reader.exit":{"connect":true,"request":{"url":"https://example.test/{event.id}"}}
  }
})";
const std::string download = R"({"events":{"sleep.enter":{"download":{
  "url":"https://example.test/frame","dest":"/frame.dat"
}}}})";

std::string queuePath(const std::string& name) { return "/plugins/" + name + "/events.jsonl"; }

void add(const std::string& name, const std::string& deviceJson, const std::string& outbox) {
  const std::string dir = "/plugins/" + name;
  PluginLocations::entries.push_back({name, dir, false, true, false});
  Storage.files[dir + "/device.json"] = deviceJson;
  Storage.files[queuePath(name)] = outbox;
}

class PluginSleepBudget : public testing::Test {
  void SetUp() override {
    Storage.files.clear();
    Storage.failReads.clear();
    PluginLocations::entries.clear();
    PluginLocations::scanComplete = true;
    freeink::fakeNow = 0;
    SecureHttpClient::sends = 0;
    SecureHttpClient::sent.clear();
    SecureHttpClient::timeouts.clear();
    SecureHttpClient::beginDelayMs = 0;
    SecureHttpClient::connectPollsAbort = true;
    SecureHttpClient::aborted = false;
    SecureHttpClient::replies.assign(8, {200, "", 1});
    WiFi = {};
    WIFI_STORE = {};
    SETTINGS = {};
    // Every case starts from a complete, empty table so retry state never
    // leaks from one case into the next (tests run in any order).
    pluginevents::refreshSubscriptions();
    Storage.reads = 0;
    PluginLocations::scans = 0;
  }
};

TEST_F(PluginSleepBudget, NewestSleepRunsFirstAndSharesFourSlotsWithConnect) {
  add("a", manifest, oneSleep + oneConnect + twoSleep + twoConnect + oneConnect + twoConnect + nonConnect);
  pluginevents::refreshSubscriptions();
  pluginevents::deliverSleepEvents();
  ASSERT_EQ(SecureHttpClient::sent.size(), 4u);
  EXPECT_EQ(SecureHttpClient::sent[0].url, "https://example.test/sleep2");
  EXPECT_EQ(SecureHttpClient::sent[1].url, "https://example.test/exit1");
  EXPECT_EQ(SecureHttpClient::sent[2].url, "https://example.test/exit2");
  EXPECT_EQ(SecureHttpClient::sent[3].url, "https://example.test/exit1");
  EXPECT_EQ(Storage.files[queuePath("a")], oneSleep + twoConnect + nonConnect);
}

TEST_F(PluginSleepBudget, FailedRequestMintAndRetryConsumeSharedSlots) {
  add("a", grant, oneSleep + oneConnect);
  add("b", manifest, twoSleep + twoConnect);
  Storage.files["/plugins/a/token.json"] = R"({"token":"old"})";
  SecureHttpClient::replies = {
      {401, "", 1}, {200, R"({"access_token":"new"})", 1}, {200, "", 1}, {500, "", 1}, {200, "", 1}, {200, "", 1}};
  pluginevents::refreshSubscriptions();
  pluginevents::deliverSleepEvents();
  ASSERT_EQ(SecureHttpClient::sent.size(), 4u);
  EXPECT_EQ(SecureHttpClient::sent[0].url, SecureHttpClient::sent[2].url);
  EXPECT_EQ(SecureHttpClient::sent[1].url, "https://example.test/auth");
  EXPECT_EQ(SecureHttpClient::sent[3].url, "https://example.test/sleep2");
  EXPECT_EQ(Storage.files[queuePath("a")], oneConnect);
  EXPECT_EQ(Storage.files[queuePath("b")], twoSleep + twoConnect);
  EXPECT_EQ(Storage.files["/plugins/a/token.json"], R"({"token":"new"})");
}

TEST_F(PluginSleepBudget, LastSlotCanFinishMintButCannotRetry) {
  add("a", manifest, oneSleep);
  add("b", manifest, oneSleep);
  add("c", grant, twoSleep + oneConnect);
  SecureHttpClient::replies = {
      {200, "", 1}, {200, "", 1}, {401, "", 1}, {200, R"({"access_token":"new"})", 1}, {200, "", 1}};
  pluginevents::refreshSubscriptions();
  pluginevents::deliverSleepEvents();
  EXPECT_EQ(SecureHttpClient::sends, 4u);
  EXPECT_EQ(Storage.files["/plugins/c/token.json"], R"({"token":"new"})");
  EXPECT_EQ(Storage.files[queuePath("c")], twoSleep + oneConnect);
}

TEST_F(PluginSleepBudget, DeadlineSpansBothPassesAndMillisWrap) {
  freeink::fakeNow = UINT32_MAX - 5500;
  add("a", manifest, oneSleep + oneConnect + twoConnect);
  SecureHttpClient::replies = {{200, "", 6000}, {200, "partial", 4000}, {200, "", 1}};
  pluginevents::refreshSubscriptions();
  pluginevents::deliverSleepEvents();
  EXPECT_EQ(SecureHttpClient::sends, 2u);
  EXPECT_EQ(SecureHttpClient::timeouts, (std::vector<uint32_t>{10000, 4000}));
  EXPECT_EQ(Storage.files[queuePath("a")], oneConnect + twoConnect);
}

TEST_F(PluginSleepBudget, CancelledDownloadKeepsPreviousFileAndQueuedId) {
  add("a", download, oneSleep);
  Storage.files["/frame.dat"] = "previous";
  SecureHttpClient::replies = {{200, "partial replacement", 10000}, {200, "", 1}};
  pluginevents::refreshSubscriptions();
  pluginevents::deliverSleepEvents();
  EXPECT_EQ(Storage.files["/frame.dat"], "previous");
  EXPECT_FALSE(Storage.exists("/frame.dat.stage"));
  EXPECT_EQ(Storage.files[queuePath("a")], oneSleep);
}

TEST_F(PluginSleepBudget, CompletedDownloadMayBePublishedAfterWindow) {
  add("a", download, oneSleep);
  Storage.files["/frame.dat"] = "previous";
  SecureHttpClient::replies = {{200, "complete", 1, 10000}};
  pluginevents::refreshSubscriptions();
  pluginevents::deliverSleepEvents();
  EXPECT_EQ(Storage.files["/frame.dat"], "complete");
  EXPECT_FALSE(Storage.exists(queuePath("a").c_str()));
}

TEST_F(PluginSleepBudget, DeadlineAfterBlockingConnectSendsNothing) {
  add("a", download, oneSleep);
  SecureHttpClient::beginDelayMs = 10000;
  SecureHttpClient::connectPollsAbort = false;
  pluginevents::refreshSubscriptions();
  pluginevents::deliverSleepEvents();
  EXPECT_EQ(SecureHttpClient::sends, 0u);
  EXPECT_FALSE(Storage.exists("/frame.dat.stage"));
  EXPECT_EQ(Storage.files[queuePath("a")], oneSleep);
}

TEST_F(PluginSleepBudget, ForegroundReplayStillAllowsAuthBeyondFourOperations) {
  add("a", grant, oneSleep + oneConnect + twoConnect + twoSleep);
  SecureHttpClient::replies = {{401, "", 1},    {200, R"({"access_token":"new"})", 1},
                               {200, "", 1},    {200, "", 5000},
                               {200, "", 5000}, {200, "", 5000}};
  pluginevents::refreshSubscriptions();
  pluginevents::drain(nullptr, 4);
  EXPECT_EQ(SecureHttpClient::sends, 6u);
  EXPECT_FALSE(Storage.exists(queuePath("a").c_str()));
}

TEST_F(PluginSleepBudget, FailedJoinDoesNotSpendBudgetOrRemoveQueuedEvent) {
  add("a", manifest, oneSleep);
  WiFi.connected = false;
  WIFI_STORE.hasCredential = true;
  pluginevents::refreshSubscriptions();
  pluginevents::deliverSleepEvents();  // joins saved Wi-Fi: the 10 s wait below
  EXPECT_EQ(freeink::fakeNow, 10000u);
  EXPECT_EQ(SecureHttpClient::sends, 0u);
  EXPECT_EQ(Storage.files[queuePath("a")], oneSleep);
}

// --- Subscription table completeness (beta.5 O-01) -------------------------

void addPlain(const std::string& name) {
  PluginLocations::entries.push_back({name, "/plugins/" + name, true, false, true});
}

// Runs the main loop's pollOnline() for `ms` of fake time, one call per 20 ms
// idle wake, the way an A4 without a touch IRQ does.
void runLoop(uint32_t ms) {
  for (uint32_t t = 0; t < ms; t += 20) {
    pluginevents::pollOnline();
    freeink::fakeNow += 20;
  }
}

class PluginSubscriptionTable : public PluginSleepBudget {};

TEST_F(PluginSubscriptionTable, SixteenPluginsEightSubscribersAreReadOnceThenNeverRescanned) {
  for (int i = 0; i < 16; ++i) {
    const std::string name = "p" + std::to_string(i);
    if (i % 2 == 0) {
      add(name, manifest, nonConnect);
    } else {
      addPlain(name);
    }
  }
  pluginevents::refreshSubscriptions();
  EXPECT_TRUE(pluginevents::subscriptionsComplete());
  EXPECT_EQ(PluginLocations::scans, 1u);
  EXPECT_EQ(Storage.reads, 8u);  // one device.json per subscriber, none for the others
  EXPECT_TRUE(pluginevents::anySubscriber(pluginevents::Event::ReaderOpen));

  // Ten minutes of idle loop, offline: nothing is scanned or read again.
  WiFi.connected = false;
  runLoop(10 * 60 * 1000);
  EXPECT_EQ(PluginLocations::scans, 1u);
  EXPECT_EQ(Storage.reads, 8u);

  // Online, every subscriber still gets its event delivered.
  WiFi.connected = true;
  pluginevents::drain(nullptr, 16);
  EXPECT_EQ(SecureHttpClient::sends, 8u);
  EXPECT_EQ(PluginLocations::scans, 1u);
}

TEST_F(PluginSubscriptionTable, NinthSubscriberIsAKnownBoundNotARetry) {
  for (int i = 0; i < 9; ++i) add("s" + std::to_string(i), manifest, "");
  pluginevents::refreshSubscriptions();
  EXPECT_TRUE(pluginevents::subscriptionsComplete());
  runLoop(60 * 1000);
  EXPECT_EQ(PluginLocations::scans, 1u);
}

TEST_F(PluginSubscriptionTable, BootDoesNotScanTwice) {
  add("a", manifest, "");
  pluginevents::refreshSubscriptions();  // main.cpp boot refresh
  runLoop(60 * 1000);                    // first loops, online
  EXPECT_EQ(PluginLocations::scans, 1u);
}

TEST_F(PluginSubscriptionTable, AbsentManifestIsCompleteAndNotRetried) {
  // A plugin listed with device.json that is gone by the time it is read.
  PluginLocations::entries.push_back({"gone", "/plugins/gone", false, true, false});
  pluginevents::refreshSubscriptions();
  EXPECT_TRUE(pluginevents::subscriptionsComplete());
  EXPECT_FALSE(pluginevents::anySubscriber(pluginevents::Event::ReaderOpen));
  runLoop(10 * 60 * 1000);
  EXPECT_EQ(PluginLocations::scans, 1u);
}

TEST_F(PluginSubscriptionTable, InvalidManifestIsCompleteAndNotRetried) {
  add("broken", "{\"events\": {", "");
  add("huge", "{\"events\":{}, \"pad\":\"" + std::string(64 * 1024, 'x') + "\"}", "");
  add("ok", manifest, "");
  pluginevents::refreshSubscriptions();
  EXPECT_TRUE(pluginevents::subscriptionsComplete());
  EXPECT_TRUE(pluginevents::anySubscriber(pluginevents::Event::ReaderOpen));
  runLoop(10 * 60 * 1000);
  EXPECT_EQ(PluginLocations::scans, 1u);
}

TEST_F(PluginSubscriptionTable, UnreadableManifestKeepsOthersAndRetriesOffline) {
  add("a", manifest, "");
  add("b", manifest, "");
  Storage.failReads.insert("/plugins/a/device.json");
  WiFi.connected = false;  // a boot with the card slow to answer, no network
  pluginevents::refreshSubscriptions();
  EXPECT_FALSE(pluginevents::subscriptionsComplete());
  EXPECT_TRUE(pluginevents::anySubscriber(pluginevents::Event::ReaderOpen));  // b

  runLoop(1000);
  EXPECT_EQ(PluginLocations::scans, 1u);  // not on every loop
  Storage.failReads.clear();              // the card answers again
  runLoop(1100);                          // first retry 2 s after the failure
  EXPECT_EQ(PluginLocations::scans, 2u);
  EXPECT_TRUE(pluginevents::subscriptionsComplete());
  runLoop(10 * 60 * 1000);
  EXPECT_EQ(PluginLocations::scans, 2u);
}

TEST_F(PluginSubscriptionTable, PartialScanIsNeverACompleteTable) {
  add("a", manifest, "");
  PluginLocations::scanComplete = false;  // a root or folder listing failed
  pluginevents::refreshSubscriptions();
  EXPECT_FALSE(pluginevents::subscriptionsComplete());
  EXPECT_TRUE(pluginevents::anySubscriber(pluginevents::Event::ReaderOpen));  // what was seen is kept

  // The same refresh through the picker's shared scan.
  std::vector<PluginLocations::Entry> seen;
  const bool complete = PluginLocations::scanPlugins(seen);
  pluginevents::refreshSubscriptions(seen, complete);
  EXPECT_FALSE(pluginevents::subscriptionsComplete());

  // A second failure in a row backs off: retried 10 s later, not 2 s.
  PluginLocations::scanComplete = true;
  runLoop(9000);
  EXPECT_FALSE(pluginevents::subscriptionsComplete());
  runLoop(1100);
  EXPECT_TRUE(pluginevents::subscriptionsComplete());
}

TEST_F(PluginSubscriptionTable, PersistentStorageErrorBacksOff) {
  add("a", manifest, "");
  Storage.failReads.insert("/plugins/a/device.json");
  WiFi.connected = false;
  pluginevents::refreshSubscriptions();
  // Retries at +2 s, +10 s, +60 s, then every 5 min: over 20 minutes that is
  // 6 retries (t = 2, 12, 72, 372, 672 and 972 s; the next is at 1272 s).
  runLoop(20 * 60 * 1000);
  EXPECT_EQ(PluginLocations::scans, 1u + 6u);
  EXPECT_FALSE(pluginevents::subscriptionsComplete());
}

TEST_F(PluginSubscriptionTable, DisablingAndReenablingPluginsRefreshesOnce) {
  add("a", manifest, "");
  pluginevents::refreshSubscriptions();
  SETTINGS.pluginsEnabled = false;
  runLoop(1000);
  EXPECT_EQ(PluginLocations::scans, 2u);
  SETTINGS.pluginsEnabled = true;
  runLoop(1000);
  EXPECT_EQ(PluginLocations::scans, 3u);
}
}  // namespace
