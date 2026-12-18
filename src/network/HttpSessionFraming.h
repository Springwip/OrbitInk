#pragma once
#include <string_view>

// Which responses leave a connection the next request may reuse. A fixed Content-Length
// body always does. A chunked body does only with SDK patch 0007, which makes a response
// complete only once its trailers were read to their end; the pinned SDK alone cannot tell
// a failed trailer read from the final empty line, so without the patch (the simulators)
// chunked responses keep no socket. Never a body that ran until the server closed.
inline bool retainHttpSessionFraming(bool hasContentLength, std::string_view transferEncoding) {
  if (transferEncoding.empty()) return hasContentLength;
#if defined(FREEINK_SECURE_HTTP_STRICT_CHUNKED_TRAILERS)
  return transferEncoding == "chunked";
#else
  return false;
#endif
}

// Why a connection was not kept, for the J3-1 log line (A4 logs N1): nullptr when it was.
inline const char* httpSessionDropReason(bool reuseOffered, bool responseComplete, bool hasContentLength,
                                         std::string_view transferEncoding) {
  if (!reuseOffered) return "one request";
  if (!responseComplete) return "closed: incomplete body";
  if (!retainHttpSessionFraming(hasContentLength, transferEncoding))
    return transferEncoding.empty() ? "closed: body without length" : "closed: chunked body";
  return nullptr;
}
