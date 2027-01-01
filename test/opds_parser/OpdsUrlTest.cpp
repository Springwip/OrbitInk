#include <OpdsSearchTemplate.h>
#include <gtest/gtest.h>

#include "util/UrlUtils.h"

TEST(OpdsUrlTest, ResolvesDocumentReferencesAndRetainsQueries) {
  const std::string base = "https://catalog.example:8443/a/b/feed.json?old=1#fragment";
  const struct {
    const char* reference;
    const char* expected;
  } cases[] = {{"next.json", "https://catalog.example:8443/a/b/next.json"},
               {"?source=https://example.com", "https://catalog.example:8443/a/b/feed.json?source=https://example.com"},
               {"?page=2", "https://catalog.example:8443/a/b/feed.json?page=2"},
               {"#section", "https://catalog.example:8443/a/b/feed.json?old=1#section"},
               {"", "https://catalog.example:8443/a/b/feed.json?old=1"},
               {"../search?q=a/b", "https://catalog.example:8443/a/search?q=a/b"},
               {"./next", "https://catalog.example:8443/a/b/next"},
               {"/new/../books/./", "https://catalog.example:8443/books/"},
               {"../../../root", "https://catalog.example:8443/root"},
               {"..", "https://catalog.example:8443/a/"},
               {".", "https://catalog.example:8443/a/b/"},
               {"/path//file", "https://catalog.example:8443/path//file"},
               {"//other.example/book", "https://other.example/book"},
               {"https://other.example/new book.epub", "https://other.example/new%20book.epub"},
               {"new book%20two.epub", "https://catalog.example:8443/a/b/new%20book%20two.epub"}};
  for (const auto& item : cases) EXPECT_EQ(UrlUtils::resolveReference(base, item.reference), item.expected);
  EXPECT_EQ(UrlUtils::resolveReference("http://example.com", "book"), "http://example.com/book");
  EXPECT_EQ(UrlUtils::resolveReference("http://example.com/catalog/", "book"), "http://example.com/catalog/book");
}
TEST(OpdsUrlTest, ExpandsBothSearchDialectsWithEscapedQuery) {
  const auto query = opdsPercentEncode("a & café");
  EXPECT_EQ(expandOpdsSearchTemplate("search{?query,title,author}", query), "search?query=a%20%26%20caf%C3%A9");
  EXPECT_EQ(expandOpdsSearchTemplate("?q={searchTerms}&page={startPage?}", query), "?q=a%20%26%20caf%C3%A9&page=");
}

// The web portal has no password: a page of another site open on the same network must not
// drive it, even under a public name that resolves to the reader.
TEST(PortalOriginTest, OnlyThePortalItselfAndAppsAreLetIn) {
  constexpr char IP[] = "192.168.1.20";
  for (const char* host : {"", "192.168.1.20", "192.168.1.20:80", "orbitink.local", "ORBITINK.LOCAL", "orbitink",
                           "orbitink.lan", "orbitink.home.arpa", "orbitink.fritz.box", "[fe80::1]"}) {
    EXPECT_FALSE(UrlUtils::isForeignHost(host)) << host;
  }
  for (const char* host :
       {"evil.example", "orbitink.evil.example:80", "orbitink.local.evil.example", "1.evil.example"}) {
    EXPECT_TRUE(UrlUtils::isForeignHost(host)) << host;
  }
  for (const char* origin : {"", "http://192.168.1.20", "http://192.168.1.20:81", "http://orbitink.local",
                             "http://orbitink.lan:80", "chrome-extension://abcdef", "capacitor://localhost"}) {
    EXPECT_TRUE(UrlUtils::isPortalOrigin(origin, IP)) << origin;
  }
  for (const char* origin :
       {"null", "http://evil.example", "https://evil.example:80", "http://192.168.1.2", "http://192.168.1.200",
        "http://192.168.1.50", "HTTPS://EVIL.EXAMPLE", "http://[fe80::1]"}) {
    EXPECT_FALSE(UrlUtils::isPortalOrigin(origin, IP)) << origin;
  }
}
