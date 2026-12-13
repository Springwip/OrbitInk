#pragma once

#include <cctype>
#include <string>

// Whether two sync server URLs name the same server. BookOrbit already receives every
// reading position through its own sync; pointing KOReader Sync at the same server would
// send each position twice and risk counting reading statistics twice there.
namespace syncserver {

// "https://Books.Example.org:443/" -> "books.example.org": no scheme (http and https reach
// the same server), lower-case host, no default port, no trailing slash. The path is kept.
inline std::string canonical(const std::string& url) {
  size_t begin = 0;
  size_t end = url.size();
  while (begin < end && std::isspace(static_cast<unsigned char>(url[begin]))) begin++;
  while (end > begin && std::isspace(static_cast<unsigned char>(url[end - 1]))) end--;
  std::string rest = url.substr(begin, end - begin);
  const size_t scheme = rest.find("://");
  if (scheme != std::string::npos) rest.erase(0, scheme + 3);
  while (!rest.empty() && rest.back() == '/') rest.pop_back();
  const size_t slash = rest.find('/');
  std::string host = rest.substr(0, slash);
  const std::string path = slash == std::string::npos ? std::string{} : rest.substr(slash);
  for (char& c : host) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  for (const char* port : {":443", ":80"}) {
    const size_t length = std::char_traits<char>::length(port);
    if (host.size() > length && host.compare(host.size() - length, length, port) == 0) {
      host.erase(host.size() - length);
      break;
    }
  }
  return host + path;
}

// "books.example.org/api/v1/koreader" -> "books.example.org".
inline std::string host(const std::string& url) {
  const std::string full = canonical(url);
  return full.substr(0, full.find('/'));
}

// Same host, whatever the path: BookOrbit serves its KOReader endpoint under
// /api/v1/koreader, and any path on that host reaches the same server.
inline bool same(const std::string& a, const std::string& b) {
  const std::string left = host(a);
  return !left.empty() && left == host(b);
}

}  // namespace syncserver
