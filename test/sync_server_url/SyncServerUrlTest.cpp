#include <gtest/gtest.h>

#include "SyncServerUrl.h"

TEST(SyncServerUrl, SameServerWhateverTheSpelling) {
  EXPECT_TRUE(syncserver::same("https://books.example.org", "https://books.example.org/"));
  EXPECT_TRUE(syncserver::same("http://Books.Example.org:80", "https://books.example.org:443/"));
  EXPECT_TRUE(syncserver::same("books.example.org", " https://books.example.org "));
  EXPECT_TRUE(syncserver::same("https://example.org/bookorbit/", "http://example.org/bookorbit"));
  // BookOrbit's own base carries its KOReader endpoint path; the host decides.
  EXPECT_TRUE(syncserver::same("https://books.example.org", "https://books.example.org/api/v1/koreader"));
}

TEST(SyncServerUrl, OtherServersDiffer) {
  EXPECT_FALSE(syncserver::same("https://books.example.org", "https://sync.example.org"));
  EXPECT_FALSE(syncserver::same("https://example.org:8443", "https://example.org"));
}

TEST(SyncServerUrl, NoServerIsNeverTheSame) {
  EXPECT_FALSE(syncserver::same("", ""));
  EXPECT_FALSE(syncserver::same("", "https://books.example.org"));
  EXPECT_FALSE(syncserver::same("https://", "https://"));
}
