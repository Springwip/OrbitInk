#pragma once
#include <string>

namespace UrlUtils {

// Omit query tokens, fragments, and credentials from diagnostic URLs.
std::string forLog(const std::string& url);

/**
 * Check if URL uses HTTPS protocol
 */
bool isHttpsUrl(const std::string& url);

/**
 * Prepend http:// if no protocol specified (server will redirect to https if needed)
 */
std::string ensureProtocol(const std::string& url);

/**
 * Extract host with protocol from URL (e.g., "http://example.com" from "http://example.com/path")
 */
std::string extractHost(const std::string& url);

/**
 * Percent-encode raw characters that a URL must not contain.
 */
std::string encodeUnsafeUrlChars(const std::string& url);

/**
 * Build full URL from server URL and path.
 * If path starts with /, it's an absolute path from the host root.
 * Otherwise, it's relative to the server URL.
 */
std::string buildUrl(const std::string& serverUrl, const std::string& path);

// Resolve an HTTP document link (including query-only and parent references).
// Unlike buildUrl's directory join, a relative link replaces the base filename.
std::string resolveReference(const std::string& baseUrl, const std::string& reference);

// Captive-portal checks use a foreign DNS host; IP, single-label and private-network hosts
// (.local, .lan, .home...) stay local. A public name that resolves to the reader is foreign
// too: that is how a page of another site reaches it as its own (DNS rebinding).
bool isForeignHost(const char* hostHeader);

// Whether a request with this Origin header may use the web portal of the reader at deviceIp:
// one of its own pages, or a client that is not a web page (none, or an extension's or an
// app's own scheme, which a page cannot send).
bool isPortalOrigin(const char* origin, const char* deviceIp);

}  // namespace UrlUtils
