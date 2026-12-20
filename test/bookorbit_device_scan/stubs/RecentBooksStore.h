#pragma once
#include <string>
struct RecentBooksStore {
  bool removeByPath(const std::string&) { return true; }
};
inline RecentBooksStore recentBooksInstance;
#define RECENT_BOOKS recentBooksInstance
