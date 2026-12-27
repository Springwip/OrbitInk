#include "HttpDownloader.h"

#include <Arduino.h>
#include <DownloadFileSwap.h>
#include <FilePublication.h>
#include <Logging.h>
#include <Memory.h>
#include <MemoryGuard.h>
#include <SecureHttpClient.h>
#include <TraceTiming.h>
#include <TransferWriteCheckpoint.h>
#include <WiFi.h>
#include <base64.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <utility>

#include "AppVersion.h"
#include "network/HttpDownloadFilename.h"
#include "network/HttpDownloadResume.h"
#include "network/HttpRedirectPolicy.h"
#include "network/HttpSessionFraming.h"
#include "network/TlsChainLog.h"
#include "network/TlsMemoryLog.h"
#include "network/WifiPowerSaveGuard.h"
#include "util/CardSpace.h"
#include "util/UrlUtils.h"

struct HttpDownloader::Session::State {
  freeink::SecureHttpClient client;
  HttpRedirectPolicy::Url origin;
  uint32_t started = 0;
  unsigned requests = 0;
};
HttpDownloader::Session::Session() = default;
HttpDownloader::Session::~Session() = default;
void HttpDownloader::Session::reset() { state_.reset(); }
freeink::SecureHttpClient* HttpDownloader::Session::acquire(const std::string& url) {
  // Arduino-ESP32's heap APIs use MALLOC_CAP_INTERNAL, not PSRAM. Require
  // headroom for subsequent parsing and a contiguous TLS-sized working block;
  // low-memory callers still use the existing one-shot transport unchanged.
  constexpr unsigned MIN_FREE = 64 * 1024;
  constexpr unsigned MIN_BLOCK = 32 * 1024;
  const uint32_t freeHeap = ESP.getFreeHeap();
  const uint32_t largestBlock = ESP.getMaxAllocHeap();
  if (!MemoryBudget::noteGuard(MemoryBudget::Guard::ConnectionSharing,
                               freeHeap >= MIN_FREE && largestBlock >= MIN_BLOCK, freeHeap, largestBlock)) {
    reset();
    return nullptr;
  }
  HttpRedirectPolicy::Url origin;
  if (!HttpRedirectPolicy::parseUrl(url, origin) || !origin.https) {
    reset();
    return nullptr;
  }
  if (state_ && (state_->requests >= 8 || uint32_t(millis() - state_->started) >= 30000 ||
                 state_->origin.host != origin.host || state_->origin.port != origin.port))
    reset();
  if (!state_) {
    // One fallible SDK-client workspace per explicitly scoped operation, not
    // permanent RAM or a second transfer buffer. SDK owns/gates TLS buffers.
    state_ = makeUniqueNoThrow<State>();
    if (!state_) {
      LOG_ERR("HTTP", "Cannot allocate scoped HTTP session");
      return nullptr;
    }
    state_->origin = std::move(origin);
    state_->started = millis();
  }
  ++state_->requests;
  return &state_->client;
}

namespace {
struct SessionGuard {
  HttpDownloader::Session* session;
  std::string* finalUrl = nullptr;
  bool success = false;
  ~SessionGuard() {
    if (!success) {
      if (session) session->reset();
      if (finalUrl) finalUrl->clear();
    }
  }
};
constexpr size_t PROGRESS_UPDATE_BYTES = 64 * 1024;
constexpr uint32_t PROGRESS_UPDATE_MS = 250;
constexpr int HTTP_TIMEOUT_MS = 60000;
// Received bytes are written to the card in blocks of this size: each checkpoint also
// rewrites the folder entry, so one per 2 KB network read cost five to ten times the write
// commands. A power cut loses one block more at most, and a resumed download fetches it again.
constexpr size_t CARD_BLOCK_BYTES = 16 * 1024;
constexpr size_t TIMED_DOWNLOAD_BYTES = 256 * 1024;  // smaller ones are not worth a log line

void logNetworkState(const char* phase) {
  LOG_DBG("HTTP", "%s: heap free=%u maxAlloc=%u wifi=%d rssi=%d", phase, ESP.getFreeHeap(), ESP.getMaxAllocHeap(),
          static_cast<int>(WiFi.status()), WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0);
}

bool isRedirect(const int status) {
  return status == 301 || status == 302 || status == 303 || status == 307 || status == 308;
}

bool isBasicChallenge(std::string_view value) {
  if (value.size() > 8192) return false;
  bool quoted = false, escaped = false, boundary = true;
  for (size_t i = 0; i < value.size(); ++i) {
    const char c = value[i];
    if (quoted) {
      if (escaped)
        escaped = false;
      else if (c == '\\')
        escaped = true;
      else if (c == '"')
        quoted = false;
      continue;
    }
    if (c == '"') {
      quoted = true;
      boundary = false;
      continue;
    }
    if (c == ',') {
      boundary = true;
      continue;
    }
    if (!boundary || c == ' ' || c == '\t') continue;
    boundary = false;
    size_t end = i;
    while (end < value.size() && value[end] != ' ' && value[end] != '\t' && value[end] != ',' && value[end] != '=')
      ++end;
    size_t next = end;
    while (next < value.size() && (value[next] == ' ' || value[next] == '\t')) ++next;
    if (HttpRedirectPolicy::equalsIgnoreCase(value.substr(i, end - i), "Basic") &&
        (next == value.size() || value[next] != '='))
      return true;
  }
  return false;
}

bool isCancelRequested(bool* cancelFlag, const HttpDownloader::CancelCallback& shouldCancel) {
  if (cancelFlag && *cancelFlag) return true;
  if (shouldCancel && shouldCancel()) {
    if (cancelFlag) *cancelFlag = true;
    return true;
  }
  return false;
}

class ProgressNotifier {
 public:
  explicit ProgressNotifier(const HttpDownloader::ProgressCallback& progress) : progress_(&progress) {}

  void setTotal(const size_t total) { total_ = total; }

  void notify(size_t downloaded, bool force) {
    // Known gap: with no Content-Length (chunked or close-delimited bodies)
    // total_ stays 0 and callers never hear about progress, so the OPDS
    // download screen sits at 0% until the transfer ends. Cancel still works
    // through shouldCancel. If a server ever does this for books, report
    // bytes on a timer with total 0 and draw an indeterminate bar.
    if (!progress_ || !*progress_ || total_ == 0) return;

    const uint32_t now = millis();
    if (force || downloaded == total_ || downloaded - lastProgressBytes_ >= PROGRESS_UPDATE_BYTES ||
        now - lastProgressMs_ >= PROGRESS_UPDATE_MS) {
      lastProgressBytes_ = downloaded;
      lastProgressMs_ = now;
      (*progress_)(downloaded, total_);
    }
  }

 private:
  size_t total_ = 0;
  size_t lastProgressBytes_ = 0;
  uint32_t lastProgressMs_ = 0;
  const HttpDownloader::ProgressCallback* progress_ = nullptr;
};

struct Sink {
  const std::vector<HttpDownloader::Header>* headers = nullptr;
  std::function<bool(const uint8_t*, size_t)> write;
  HttpDownloader::ProgressCallback progress;
  bool* cancelFlag = nullptr;
  HttpDownloader::CancelCallback shouldCancel;
  size_t resumeOffset = 0;
  size_t downloaded = 0;
  size_t total = 0;
  bool rangeIgnored = false;
  bool retryable = false;
  bool invalidResponse = false;
  size_t responseEnd = 0;
  std::string validator;
  std::function<bool(std::string_view)> prepareDestination;
  HttpDownloader::DownloadError destinationError = HttpDownloader::OK;
  const HttpDownloader::DownloadOptions* options = nullptr;
  HttpRequestDiagnostics* diagnostics = nullptr;
};

bool acceptsBody(const Sink& sink, size_t count) {
  return HttpDownloadResume::accepts(sink.downloaded, sink.responseEnd, count) &&
         HttpDownloadResume::accepts(sink.downloaded, sink.options->maxBytes, count) &&
         HttpDownloadResume::accepts(sink.downloaded, sink.options->expectedBytes, count);
}

bool acceptsUrl(const Sink& sink, std::string_view url) {
  if (sink.options->allowUrl && !sink.options->allowUrl(url, sink.options->urlContext)) {
    LOG_ERR("HTTP", "URL rejected by download policy");
    return false;
  }
  return true;
}

bool hasExpectedSize(const Sink& sink) {
  if (sink.options->expectedBytes && sink.downloaded != sink.options->expectedBytes) {
    LOG_ERR("HTTP", "Size mismatch: got %zu, expected %zu", sink.downloaded, sink.options->expectedBytes);
    return false;
  }
  return true;
}

// Called before any response bytes reach the output, including empty bodies.
bool prepareResponse(Sink& sink, int status, std::string_view range, bool hasLength, size_t length,
                     const std::string& validator, std::string_view disposition) {
  if (status != 200 && status != 206) return false;
  if (status == 200 && sink.resumeOffset > 0) {
    sink.rangeIgnored = true;
    return false;
  }
  if (status == 206) {
    if ((!sink.validator.empty() && !validator.empty() && sink.validator != validator) ||
        !HttpDownloadResume::range(range, sink.resumeOffset, sink.total, hasLength, length, sink.total,
                                   sink.responseEnd)) {
      LOG_ERR("HTTP", "Invalid resumed response");
      sink.invalidResponse = true;
      return false;
    }
  } else if (status == 200) {
    sink.total = hasLength ? length : 0;
    sink.responseEnd = sink.total;
    sink.validator = validator;
    // Published at once: a caller can record the version before the first byte is written.
    if (sink.options->resumeValidator) *sink.options->resumeValidator = validator;
  } else {
    return false;
  }
  if ((sink.options->maxBytes && sink.total > sink.options->maxBytes) ||
      (sink.options->expectedBytes && (hasLength || status == 206) && sink.total != sink.options->expectedBytes) ||
      !acceptsBody(sink, 0)) {
    LOG_ERR("HTTP", "Response exceeds download size policy");
    sink.invalidResponse = true;
    return false;
  }
  if (sink.prepareDestination && !sink.prepareDestination(disposition)) return false;
  return true;
}

std::string_view responseDisposition(const freeink::SecureHttpClient& http, const Sink& sink) {
  if (!sink.prepareDestination) return {};
  const auto* header = http.getUniqueHeader("content-disposition");
  return header ? std::string_view(*header) : std::string_view{};
}

std::string responseValidator(const freeink::SecureHttpClient& http) {
  std::string value = http.getHeader("etag");
  if (value.empty() || value.compare(0, 2, "W/") == 0 || value.size() > 128) value = http.getHeader("last-modified");
  if (value.size() > 128) value.clear();
  return value;
}

// One INF line per new https connection (beta.4 J3-1): how long the request took to its
// first body byte, the key types of the chain the server sent, and whether the connection
// is kept for the next request or why not (A4 logs N1). A reused connection stays at DBG level.
void logConnectionTiming(const std::string& host, const char* dropReason, const uint32_t chainsBefore,
                         const uint32_t requestStarted, const uint32_t firstByteMs) {
  const bool sessionKept = dropReason == nullptr;
  const uint32_t totalMs = millis() - requestStarted;
  if (tls_chain_log::verifiedChains() != chainsBefore) {
    char chain[96];
    tls_chain_log::describeLastChain(chain, sizeof(chain));
    LOG_INF("HTTP", "New TLS connection to %s: first byte %lu ms, request %lu ms, %s, chain %s", host.c_str(),
            static_cast<unsigned long>(firstByteMs), static_cast<unsigned long>(totalMs),
            sessionKept ? "kept for the next request" : dropReason, chain);
  } else {
    LOG_DBG("HTTP", "Request on a reused connection to %s: first byte %lu ms, request %lu ms, %s", host.c_str(),
            static_cast<unsigned long>(firstByteMs), static_cast<unsigned long>(totalMs),
            sessionKept ? "kept for the next request" : dropReason);
  }
}

// GET with the connection opened ahead of it, so that the memory line covers the handshake
// alone. SecureHttpClient would open it in the same way and finds it done; when it cannot be
// opened, the request is not sent, or it would wait for the same server a second time.
// Plain http has nothing to measure and keeps its single step.
int openThenGet(freeink::SecureHttpClient& http, const bool https,
                const std::function<bool(const uint8_t*, size_t)>& onData, const std::function<bool()>& shouldAbort) {
  if (https) {
    [[maybe_unused]] const uint32_t chainsBefore = tls_chain_log::verifiedChains();
    [[maybe_unused]] tls_memory_log::Probe probe;
    if (!http.connect(shouldAbort)) return -1;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
    if (tls_chain_log::verifiedChains() != chainsBefore) probe.log(http.tlsVersion(), http.tlsCipher());
#endif
  }
  return http.GET(onData, shouldAbort);
}

struct Credentials {
  const std::string& username;
  const std::string& password;
  HttpRedirectPolicy::Url origin;  // the only one they are sent to
  bool present = false;
};

// One request of a download: the URL asked for, or the one a redirect led to.
struct Hop {
  const std::string& url;
  HttpRedirectPolicy::Url origin;
  bool parsed = false;
  bool sendAuthorization = false;
};

// What the body callback keeps from one chunk to the next, for one request.
struct BodyState {
  ProgressNotifier& progress;
  bool prepared = false;  // the response was accepted, the output is ready
  size_t challengeBytes = 0;
  bool challengeRejected = false;
  uint32_t requestStarted = 0;
  uint32_t firstByteMs = 0;
};

Hop describeHop(const std::string& url, const Credentials& credentials) {
  Hop hop{url};
  hop.parsed = HttpRedirectPolicy::parseUrl(url, hop.origin);
  hop.sendAuthorization =
      hop.parsed && HttpRedirectPolicy::shouldSendAuthorization(hop.origin, credentials.origin, credentials.present);
  return hop;
}

// Cross-origin hops get neither the caller's headers nor the Basic credentials.
void addRequestHeaders(freeink::SecureHttpClient& http, const Sink& sink, const Hop& hop,
                       const Credentials& credentials) {
  // Replace SecureHttpClient's built-in User-Agent so strict servers receive
  // exactly one header while retaining OrbitInk's device/version identity.
  http.setUserAgent(AppVersion::userAgent());
  if (sink.headers && hop.parsed && HttpRedirectPolicy::shouldSendAuthorization(hop.origin, credentials.origin, true)) {
    for (const auto& h : *sink.headers) http.addHeader(h.first, h.second);
  }
  if (sink.resumeOffset > 0) {
    char rangeHeader[40];
    snprintf(rangeHeader, sizeof(rangeHeader), "bytes=%zu-", sink.resumeOffset);
    http.addHeader("Range", rangeHeader);
    if (!sink.validator.empty()) http.addHeader("If-Range", sink.validator);
    LOG_DBG("HTTP", "Resuming download at byte %zu", sink.resumeOffset);
  }
  if (hop.sendAuthorization) {
    const std::string pair = credentials.username + ":" + credentials.password;
    const String encoded = base64::encode(pair.c_str());
    http.addHeader("Authorization", std::string("Basic ") + encoded.c_str());
  }
}

bool prepareFromHeaders(Sink& sink, const int status, const freeink::SecureHttpClient& http) {
  return prepareResponse(sink, status, http.getHeader("content-range"), http.hasContentLength(),
                         http.getContentLength(), responseValidator(http), responseDisposition(http, sink));
}

bool receiveChallenge(const Sink& sink, BodyState& body, const uint8_t* data, const size_t len) {
  if (len > 8192 - body.challengeBytes || !sink.options->authChallenge(data, len)) {
    body.challengeRejected = true;
    return false;
  }
  body.challengeBytes += len;
  return true;
}

// One chunk of the response; false ends the transfer. Other statuses are read and dropped.
bool receiveBody(const freeink::SecureHttpClient& http, Sink& sink, BodyState& body, const uint8_t* data,
                 const size_t len) {
  if (body.firstByteMs == 0) body.firstByteMs = std::max<uint32_t>(1, millis() - body.requestStarted);
  const int status = http.getStatus();
  if (status == 401 && sink.options->authChallenge) return receiveChallenge(sink, body, data, len);
  if (status != 200 && status != 206) return true;
  if (!body.prepared) {
    if (!prepareFromHeaders(sink, status, http)) return false;
    body.prepared = true;
    body.progress.setTotal(sink.total);
  }
  if (!acceptsBody(sink, len)) {
    LOG_ERR("HTTP", "Response exceeds download size policy");
    sink.invalidResponse = true;
    return false;
  }
  if (!sink.write(data, len)) {
    if (sink.diagnostics) sink.diagnostics->callbackRejected = true;
    return false;
  }
  sink.downloaded += len;
  body.progress.notify(sink.downloaded, false);
  return true;
}

// The GET itself, with the log line of its connection.
int sendRequest(freeink::SecureHttpClient& http, Sink& sink, const Hop& hop, BodyState& body, const bool reuseOffered) {
  LOG_DBG("HTTP", "GET: %s", UrlUtils::forLog(hop.url).c_str());
  // J3-1: a verified chain during this GET means it opened a new connection; the time to
  // the first body byte is then mostly the TLS handshake.
  const uint32_t chainsBefore = tls_chain_log::verifiedChains();
  body.requestStarted = millis();
  const int status = openThenGet(
      http, hop.origin.https,
      [&http, &sink, &body](const uint8_t* data, const size_t len) { return receiveBody(http, sink, body, data, len); },
      [&sink]() { return isCancelRequested(sink.cancelFlag, sink.shouldCancel); });
  // Decided as runHop() decides it (a later failure still drops it).
  logConnectionTiming(hop.origin.host,
                      httpSessionDropReason(reuseOffered, http.responseComplete(), http.hasContentLength(),
                                            http.getHeader("transfer-encoding")),
                      chainsBefore, body.requestStarted, body.firstByteMs);
  return status;
}

bool offersBasic(const freeink::SecureHttpClient& http) {
  const auto* unique = http.getUniqueHeader("www-authenticate");
  if (unique) return isBasicChallenge(*unique);
  if (ESP.getFreeHeap() < 24 * 1024 || ESP.getMaxAllocHeap() < 12 * 1024) return false;
  // The pinned SDK exposes repeated fields only as a copy: at most
  // 8192 header bytes + 64 pairs, only on this cold 401 path, released
  // before retrying. Do not copy headers for successful feed requests.
  const auto headers = http.getHeaders();
  return std::any_of(headers.begin(), headers.end(), [](const auto& header) {
    return header.first == "www-authenticate" && isBasicChallenge(header.second);
  });
}

void noteRequest(HttpRequestDiagnostics& diagnostics, const Hop& hop, const Credentials& credentials) {
  diagnostics.attempted = true;
  diagnostics.authorizationOriginMatched = hop.parsed && HttpRedirectPolicy::sameOrigin(hop.origin, credentials.origin);
  diagnostics.authorizationWithheld = credentials.present && !hop.sendAuthorization;
}

void noteAnswer(HttpRequestDiagnostics& diagnostics, const freeink::SecureHttpClient& http, const int status,
                const bool challengeRejected) {
  diagnostics.status = http.getStatus();
  if (http.getStatus() == 401 && offersBasic(http)) diagnostics.basicChallenge = true;
  diagnostics.challengeComplete = status == 401 && !challengeRejected && http.responseComplete();
}

// The answers that end a download whatever their body holds; OK for the others.
HttpDownloader::DownloadError checkAnswer(const freeink::SecureHttpClient& http, Sink& sink, const Hop& hop,
                                          const int status) {
  if (http.aborted()) return HttpDownloader::ABORTED;
  if (status == 401 || status == 403) return HttpDownloader::UNAUTHORIZED;
  if (sink.rangeIgnored) {
    LOG_DBG("HTTP", "Server ignored range request; restarting download");
    return HttpDownloader::HTTP_ERROR;
  }
  if (sink.invalidResponse) return HttpDownloader::HTTP_ERROR;
  if (status < 0) {
    sink.retryable = !http.callbackAborted();
    LOG_ERR("HTTP", "Request failed: %s", UrlUtils::forLog(hop.url).c_str());
    logNetworkState("Request failure");
    return HttpDownloader::HTTP_ERROR;
  }
  return HttpDownloader::OK;
}

// The URL a redirect leads to, false when it must not be followed.
bool redirectTarget(const freeink::SecureHttpClient& http, const Hop& hop, std::string& target) {
  const std::string location = http.getHeader("location");
  if (location.empty()) {
    LOG_ERR("HTTP", "Redirect missing Location header");
    return false;
  }
  target = HttpRedirectPolicy::buildRedirectUrl(hop.url, location);
  HttpRedirectPolicy::Url redirect;
  if (!HttpRedirectPolicy::parseUrl(target, redirect)) {
    LOG_ERR("HTTP", "Rejected redirect with unsupported Location");
    return false;
  }
  if (hop.parsed && !HttpRedirectPolicy::isAllowedRedirect(hop.origin, redirect)) {
    LOG_ERR("HTTP", "Rejected HTTPS downgrade: host=%s", redirect.host.c_str());
    return false;
  }
  LOG_DBG("HTTP", "Redirecting to: %s", redirect.host.c_str());
  return true;
}

// Whether the body was received whole, as announced and written.
HttpDownloader::DownloadError completeBody(const freeink::SecureHttpClient& http, Sink& sink, const BodyState& body,
                                           const int status) {
  if (!body.prepared && !prepareFromHeaders(sink, status, http)) {
    LOG_ERR("HTTP", "Rejected response: %d", status);
    return HttpDownloader::HTTP_ERROR;
  }
  if (http.callbackAborted()) {
    LOG_ERR("HTTP", "Write failed after %zu/%zu bytes", sink.downloaded, sink.total);
    return HttpDownloader::FILE_ERROR;
  }
  if (!http.responseComplete() || (sink.total && sink.downloaded != sink.total)) {
    sink.retryable = true;
    LOG_ERR("HTTP", "Incomplete: got %zu of %zu bytes", sink.downloaded, sink.total);
    return HttpDownloader::HTTP_ERROR;
  }
  if (!hasExpectedSize(sink)) return HttpDownloader::HTTP_ERROR;
  body.progress.notify(sink.downloaded, true);
  return isCancelRequested(sink.cancelFlag, sink.shouldCancel) ? HttpDownloader::ABORTED : HttpDownloader::OK;
}

// One request and its answer. OK with an empty redirectUrl once the body is complete, OK with the
// URL to ask for next after a redirect.
HttpDownloader::DownloadError runHop(const Hop& hop, const Credentials& credentials, Sink& sink,
                                     ProgressNotifier& progress, std::string& redirectUrl) {
  HttpDownloader::Session* const session = sink.options->session;
  freeink::SecureHttpClient localHttp;
  auto* retained = session ? session->acquire(hop.url) : nullptr;
  auto& http = retained ? *retained : localHttp;
  http.setReuse(retained != nullptr);
  http.setTimeout(HTTP_TIMEOUT_MS);
  // The server's certificate is verified (default trust).
  if (!http.begin(hop.url)) {
    LOG_ERR("HTTP", "Rejected URL: %s", UrlUtils::forLog(hop.url).c_str());
    return HttpDownloader::HTTP_ERROR;
  }
  addRequestHeaders(http, sink, hop, credentials);
  if (sink.diagnostics) noteRequest(*sink.diagnostics, hop, credentials);

  BodyState body{progress};
  const int status = sendRequest(http, sink, hop, body, retained != nullptr);
  // GET can fail after receiving headers (including a truncated 200).
  HttpDownloader::lastHttpStatus = http.getStatus();
  if (sink.diagnostics) noteAnswer(*sink.diagnostics, http, status, body.challengeRejected);
  const auto refused = checkAnswer(http, sink, hop, status);
  if (refused != HttpDownloader::OK) return refused;

  if (isRedirect(status)) {
    if (!redirectTarget(http, hop, redirectUrl)) return HttpDownloader::HTTP_ERROR;
    if (session) session->reset();
    return HttpDownloader::OK;
  }
  const auto result = completeBody(http, sink, body, status);
  if (result == HttpDownloader::OK && session &&
      !retainHttpSessionFraming(http.hasContentLength(), http.getHeader("transfer-encoding")))
    session->reset();
  return result;
}

HttpDownloader::DownloadError followRedirects(const std::string& url, const Credentials& credentials, Sink& sink) {
  std::string currentUrl = url;
  ProgressNotifier progressNotifier(sink.progress);

  for (uint16_t hop = 0; hop <= sink.options->maxRedirects; ++hop) {
    if (isCancelRequested(sink.cancelFlag, sink.shouldCancel)) return HttpDownloader::ABORTED;
    if (!acceptsUrl(sink, currentUrl)) return HttpDownloader::HTTP_ERROR;
    if (sink.diagnostics) *sink.diagnostics = {};
    std::string redirectUrl;
    const auto result = runHop(describeHop(currentUrl, credentials), credentials, sink, progressNotifier, redirectUrl);
    if (result != HttpDownloader::OK) return result;
    if (redirectUrl.empty()) {
      if (sink.options->finalUrl) *sink.options->finalUrl = currentUrl;
      return HttpDownloader::OK;
    }
    currentUrl = std::move(redirectUrl);
  }

  LOG_ERR("HTTP", "Redirect limit exceeded");
  return HttpDownloader::HTTP_ERROR;
}

HttpDownloader::DownloadError runGet(const std::string& url, const std::string& username, const std::string& password,
                                     const std::string_view authorizationOrigin, Sink& sink) {
  trace::Span traceNetwork(trace::Phase::Network);
  HttpDownloader::lastHttpStatus = 0;
  Credentials credentials{username, password};
  const std::string_view credentialUrl = authorizationOrigin.empty() ? std::string_view(url) : authorizationOrigin;
  const bool originValid = HttpRedirectPolicy::parseUrl(credentialUrl, credentials.origin);
  credentials.present = !username.empty() && !password.empty() && originValid;
  const auto result = followRedirects(url, credentials, sink);
  // Any failure drops the kept connection.
  if (result != HttpDownloader::OK && sink.options->session) sink.options->session->reset();
  return result;
}
}  // namespace

int HttpDownloader::lastHttpStatus = 0;

bool HttpDownloader::fetchUrl(const std::string& url, Stream& outContent, const std::string& username,
                              const std::string& password) {
  return fetchUrl(
      url, [&outContent](const uint8_t* data, size_t len) { return outContent.write(data, len) == len; }, username,
      password);
}

bool HttpDownloader::fetchUrl(const std::string& url, std::string& outContent, const std::string& username,
                              const std::string& password) {
  outContent.clear();
  return fetchUrl(
      url,
      [&outContent](const uint8_t* data, size_t len) {
        outContent.append(reinterpret_cast<const char*>(data), len);
        return true;
      },
      username, password);
}

bool HttpDownloader::fetchUrl(const std::string& url, const DataCallback& onData, const std::string& username,
                              const std::string& password) {
  return streamUrl(url, onData, nullptr, username, password) == OK;
}

HttpDownloader::DownloadError HttpDownloader::streamUrl(const std::string& url, const DataCallback& onData,
                                                        ProgressCallback progress, const std::string& username,
                                                        const std::string& password, DownloadOptions options,
                                                        HttpRequestDiagnostics* diagnostics) {
  if (diagnostics) *diagnostics = {};
  if (options.finalUrl) options.finalUrl->clear();
  SessionGuard sessionGuard{options.session, options.finalUrl};
  WifiPowerSaveGuard wifiPowerSaveGuard;
  (void)wifiPowerSaveGuard;

  if (!onData) {
    LOG_ERR("HTTP", "Fetch failed: missing data callback");
    return HTTP_ERROR;
  }

  Sink sink;
  sink.options = &options;
  sink.diagnostics = diagnostics;
  sink.headers = options.headers;
  sink.write = onData;
  sink.progress = std::move(progress);
  sink.shouldCancel = std::move(options.shouldCancel);
  const auto result = runGet(url, username, password, options.authorizationOrigin, sink);
  // The guard reads success in its destructor to discard failed sessions and their final URLs.
  // cppcheck-suppress unreadVariable
  sessionGuard.success = result == OK;
  return result;
}

HttpDownloader::DownloadError HttpDownloader::downloadToFile(const std::string& url, const std::string& destPath,
                                                             ProgressCallback progress, bool* cancelFlag,
                                                             const std::string& username, const std::string& password,
                                                             DownloadOptions options) {
  if (options.finalUrl) options.finalUrl->clear();
  SessionGuard sessionGuard{options.session, options.finalUrl};
  WifiPowerSaveGuard wifiPowerSaveGuard;
  (void)wifiPowerSaveGuard;

  if (options.useServerFilename && !options.stageAsPart) {
    LOG_ERR("HTTP", "Server filenames require staged replacement");
    return FILE_ERROR;
  }
  std::string destination = destPath;
  if (options.resolvedPath) *options.resolvedPath = destination;
  if (options.stageAsPart && !FilePublication::recover()) return FILE_ERROR;
  std::string writePath = destination;
  if (!options.useServerFilename && options.stageAsPart &&
      !FilePublication::stagePath(destination, "http-download", writePath))
    return FILE_ERROR;
  bool outputPrepared = !options.useServerFilename;
  size_t resumeOffset = 0;
  if (outputPrepared && options.resumePartial && Storage.exists(writePath.c_str())) {
    FsFile existingFile;
    if (Storage.openFileForRead("HTTP", writePath.c_str(), existingFile)) {
      const size_t existingSize = existingFile.fileSize();
      if (!existingFile.close()) {
        LOG_ERR("HTTP", "Could not close partial file before resuming");
        return FILE_ERROR;
      }
      resumeOffset = existingSize;
    }
  }

  if (outputPrepared && resumeOffset == 0 && Storage.exists(writePath.c_str())) {
    Storage.remove(writePath.c_str());
  }

  Sink sink;
  sink.options = &options;
  sink.headers = options.headers;
  sink.progress = std::move(progress);
  sink.cancelFlag = cancelFlag;
  sink.shouldCancel = std::move(options.shouldCancel);
  sink.resumeOffset = resumeOffset;
  if (resumeOffset > 0 && options.resumeValidator) sink.validator = *options.resumeValidator;

  if (options.useServerFilename) {
    sink.prepareDestination = [&](std::string_view disposition) {
      std::string name;
      const bool hasServerName = HttpDownloadFilename::parse(disposition, name);
      if (outputPrepared) {
        // A resumed response may omit Content-Disposition. If supplied, its
        // valid name must agree with the first response; never change identity
        // or append bytes to a different book mid-transfer.
        if (hasServerName) {
          const size_t slash = destination.rfind('/');
          if (name != destination.substr(slash == std::string::npos ? 0 : slash + 1)) {
            LOG_ERR("HTTP", "Server filename changed during download");
            sink.destinationError = HTTP_ERROR;
            return false;
          }
        }
        return true;
      }
      if (hasServerName) {
        const size_t slash = destPath.rfind('/');
        destination.assign(destPath, 0, slash == std::string::npos ? 0 : slash + 1);
        destination += name;
      } else {
        LOG_INF("HTTP", "Using generated filename: server name missing or unsafe");
      }
      if (options.resolvedPath) *options.resolvedPath = destination;
      if (!FilePublication::recover()) {
        sink.destinationError = FILE_ERROR;
        return false;
      }
      if (Storage.exists(destination.c_str()) && options.overwriteApprovedPath != destination) {
        sink.destinationError = FILE_EXISTS;
        return false;
      }
      if (!FilePublication::stagePath(destination, "http-download", writePath)) {
        sink.destinationError = FILE_ERROR;
        return false;
      }
      // Cross-session partials have no retained validator; start fresh. In-call
      // reconnects below keep the path, version validator and exact byte offset.
      if (Storage.exists(writePath.c_str()) && !Storage.remove(writePath.c_str())) {
        LOG_ERR("HTTP", "Could not restart partial download");
        sink.destinationError = FILE_ERROR;
        return false;
      }
      outputPrepared = true;
      return true;
    };
  }

  FsFile file;
  bool fileOpen = false;
  bool checkpointFailed = false;
#ifndef SIMULATOR
  bool spaceChecked = false;
#endif
  bool insufficientSpace = false;
  auto openOutputFile = [&]() {
    if (fileOpen) return true;
#ifndef SIMULATOR
    // The host storage shim does not expose card capacity.
    const size_t requiredTotal = options.expectedBytes ? options.expectedBytes : sink.total;
    if (options.checkFreeSpace && !spaceChecked && requiredTotal > 0) {
      spaceChecked = true;
      // Some SD transports cannot report capacity, and counting a FAT32 card's free space
      // can take minutes (see CardSpace). Either way the write is left to fail, and a full
      // card is told apart once it has.
      const uint64_t totalBytes = Storage.totalBytes();
      if (totalBytes > 0 && requiredTotal > sink.resumeOffset && CardSpace::isQuickToCount()) {
        const uint64_t usedBytes = Storage.usedBytes();
        const uint64_t freeBytes = totalBytes > usedBytes ? totalBytes - usedBytes : 0;
        // Existing destinations remain included in usedBytes: replacement
        // needs space for the entire staged payload beside the old source.
        const uint64_t neededBytes = requiredTotal - sink.resumeOffset;
        if (freeBytes < neededBytes) {
          LOG_ERR("HTTP", "Insufficient SD space: free=%llu required=%llu", static_cast<unsigned long long>(freeBytes),
                  static_cast<unsigned long long>(neededBytes));
          insufficientSpace = true;
          return false;
        }
      }
    }
#endif
    if (sink.resumeOffset > 0) {
      file = Storage.open(writePath.c_str(), O_WRONLY | O_APPEND);
    } else {
      fileOpen = Storage.openFileForWrite("HTTP", writePath.c_str(), file);
      if (!fileOpen) {
        LOG_ERR("HTTP", "Failed to open file for writing");
        return false;
      }
    }
    fileOpen = file;
    if (!fileOpen) {
      LOG_ERR("HTTP", "Failed to open file for writing");
    }
    return fileOpen;
  };

  // In PSRAM: the internal heap is what the TLS session needs. Without the block, each
  // received buffer goes straight to the card.
  const HeapByteBuffer cardBlock = makePsramByteBufferNoThrow(CARD_BLOCK_BYTES);
  size_t cardBlockUsed = 0;
  uint32_t cardMs = 0;
  const uint32_t transferStarted = millis();
  auto writeToCard = [&](const uint8_t* data, const size_t len) {
    const uint32_t started = millis();
    const bool written = FsHelpers::writeAndCheckpoint(file, data, len);
    cardMs += millis() - started;
    if (written) return true;
    checkpointFailed = true;
    LOG_ERR("HTTP", "Failed to checkpoint downloaded bytes");
    return false;
  };
  auto flushCardBlock = [&]() {
    const size_t pending = std::exchange(cardBlockUsed, 0);
    return pending == 0 || writeToCard(cardBlock.get(), pending);
  };

  sink.write = [&](const uint8_t* data, size_t len) {
    if (!openOutputFile()) return false;
    if (!cardBlock) return writeToCard(data, len);
    while (len > 0) {
      const size_t count = std::min(len, CARD_BLOCK_BYTES - cardBlockUsed);
      memcpy(&cardBlock[cardBlockUsed], data, count);
      cardBlockUsed += count;
      data += count;
      len -= count;
      if (cardBlockUsed == CARD_BLOCK_BYTES && !flushCardBlock()) return false;
    }
    return true;
  };

  DownloadError result = HTTP_ERROR;
  HttpDownloadResume::RetryBudget budget;
  do {
    if (isCancelRequested(sink.cancelFlag, sink.shouldCancel)) {
      result = ABORTED;
      break;
    }
    const size_t before = sink.resumeOffset;
    sink.downloaded = before;
    sink.rangeIgnored = sink.retryable = sink.invalidResponse = false;
    sink.responseEnd = 0;
    result = runGet(url, username, password, options.authorizationOrigin, sink);
    if (sink.destinationError != OK) result = sink.destinationError;
    if (fileOpen) {
      // Before any retry: it resumes at sink.downloaded, which counts the pending bytes.
      const bool flushed = flushCardBlock();
      const bool synced = file.sync();
      const bool closed = file.close();
      fileOpen = false;
      if (!flushed || !synced || !closed) {
        LOG_ERR("HTTP", "Failed to finish downloaded file");
        result = FILE_ERROR;
      }
    }
    if (result != HTTP_ERROR || (!sink.retryable && !sink.rangeIgnored)) break;
    if (sink.rangeIgnored || (sink.downloaded > 0 && sink.validator.empty())) {
      // Without a version validator, reconnecting must restart to avoid mixing revisions.
      // Close before reopening: SdFat permits only one handle per path.
      if (Storage.exists(writePath.c_str()) && !Storage.remove(writePath.c_str())) {
        LOG_ERR("HTTP", "Failed to restart partial download");
        result = FILE_ERROR;
        break;
      }
      sink.downloaded = sink.total = 0;
#ifndef SIMULATOR
      spaceChecked = false;
#endif
    }
    if (!budget.again(before, sink.downloaded) || budget.attempts >= (options.maxAttempts ? options.maxAttempts : 1))
      break;
    sink.resumeOffset = sink.downloaded;
    LOG_INF("HTTP", "Retrying download at byte %zu (attempt %u): internal heap free=%u max=%u", sink.resumeOffset,
            budget.attempts + 1, ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    // Short, cancellable backoff on stalled connections; no extra task/buffer.
    for (unsigned i = 0; i < 10; ++i) {
      if (isCancelRequested(sink.cancelFlag, sink.shouldCancel)) break;
      delay(20);
    }
  } while (true);
  const size_t received = sink.downloaded > resumeOffset ? sink.downloaded - resumeOffset : 0;
  if (received >= TIMED_DOWNLOAD_BYTES) {
    LOG_INF("HTTP", "Received %zu bytes in %lu ms, of which %lu ms writing to the SD card", received,
            static_cast<unsigned long>(millis() - transferStarted), static_cast<unsigned long>(cardMs));
  }
  if (options.resumeValidator) *options.resumeValidator = sink.validator;
  if (insufficientSpace) result = INSUFFICIENT_SPACE;

  if (result == ABORTED) {
    // A cancel the caller asked for (a touch during a cover download, Back during a book
    // download) is not an error (0.1.0-beta.3 A4 report D7).
    LOG_INF("HTTP", "Transfer cancelled: downloaded=%zu expected=%zu", sink.downloaded, sink.total);
  } else if (result != OK) {
    LOG_ERR("HTTP", "Transfer failed: error=%d downloaded=%zu expected=%zu preservePartial=%d resumePartial=%d",
            static_cast<int>(result), sink.downloaded, sink.total, options.preservePartial, options.resumePartial);
  }
  if (result != OK) {
#ifndef SIMULATOR
    // A card that filled up and an I/O error both end as a failed write, which SdFat does
    // not tell apart. The used bytes can be up to 20 seconds old, which is close enough.
    if (result == FILE_ERROR) {
      const uint64_t totalBytes = Storage.totalBytes();
      const uint64_t usedBytes = Storage.usedBytes();
      LOG_ERR("HTTP", "SD card after the failed write: %llu of %llu bytes used",
              static_cast<unsigned long long>(usedBytes), static_cast<unsigned long long>(totalBytes));
      // The write stopped short of the end. Without a length, a full card has no cluster left.
      const uint64_t freeBytes = totalBytes > usedBytes ? totalBytes - usedBytes : 0;
      const uint64_t neededBytes = sink.total > sink.downloaded ? sink.total - sink.downloaded : 1;
      if (options.checkFreeSpace && totalBytes > 0 && freeBytes < neededBytes) result = INSUFFICIENT_SPACE;
    }
#endif
    if (outputPrepared && (result == ABORTED || !options.preservePartial || checkpointFailed)) {
      // A cancel before the first byte never created the file: nothing to remove.
      if (Storage.exists(writePath.c_str()) && !Storage.remove(writePath.c_str()))
        LOG_ERR("HTTP", "Could not remove uncheckpointed partial file");
    }
    return result;
  }

  if (sink.downloaded == 0) {
    LOG_ERR("HTTP", "Download failed: no data received");
    if (!options.preservePartial) {
      Storage.remove(writePath.c_str());
    }
    return HTTP_ERROR;
  }

  if (sink.total > 0 && sink.downloaded != sink.total) {
    LOG_ERR("HTTP", "Size mismatch: got %zu, expected %zu", sink.downloaded, sink.total);
    if (!options.preservePartial) {
      Storage.remove(writePath.c_str());
    }
    return HTTP_ERROR;
  }

  if ((options.validate && !options.validate(writePath)) ||
      (options.validateWithContext && !options.validateWithContext(writePath, options.validationContext))) {
    LOG_ERR("HTTP", "Downloaded file failed validation: %s", writePath.c_str());
    Storage.remove(writePath.c_str());
    return HTTP_ERROR;
  }

  if (isCancelRequested(sink.cancelFlag, sink.shouldCancel)) {
    Storage.remove(writePath.c_str());
    return ABORTED;
  }
  if (options.stageAsPart) {
    // keepReplaced leaves the replaced copy at "<destination>.old" for the caller, which the
    // journaled publication would delete.
    const bool published =
        options.keepReplaced
            ? DownloadFileSwap::publishFrom(destination, writePath, options.requireBackupCleanup, true)
            : FilePublication::publish(writePath.c_str(), destination.c_str(), true, options.requireBackupCleanup);
    if (!published) return FILE_ERROR;
  }

  sessionGuard.success = true;
  return OK;
}
