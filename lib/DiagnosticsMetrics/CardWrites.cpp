#include "CardWrites.h"

#include <StoragePaths.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>

namespace metrics::card {
namespace {
constexpr size_t FAMILIES = static_cast<size_t>(Family::Count);
constexpr const char* NAMES[FAMILIES] = {"settings", "reading", "cache", "transfer", "journal", "other"};

struct Slot {
  std::atomic<uint32_t> files{0};
  std::atomic<uint32_t> bytes{0};
  std::atomic<uint32_t> calls{0};
  std::atomic<uint32_t> syncs{0};
};
Slot slots[FAMILIES];

struct Rule {
  const char* prefix;
  Family family;
};

// Names under the data folder, matched by their first letters so that the .tmp and .bak of a
// safe write count with their file. The first match wins: longer names come before shorter.
constexpr Rule RULES[] = {
    {"diagnostics/", Family::Journal},
    {"sync.", Family::Journal},
    {"xfer/", Family::Transfer},
    {"ota-update", Family::Transfer},
    {"usb-upload", Family::Transfer},
    {"bookorbit_partial", Family::Transfer},
    {"hyphenation/", Family::Transfer},
    {"bookmarks/", Family::Reading},
    {"clipping", Family::Reading},
    {"daily_", Family::Reading},
    {"global_stats", Family::Reading},
    {"synced_stats", Family::Reading},
    {"stats-backup/", Family::Reading},
    {"recent.", Family::Reading},
    {"bookorbit_states", Family::Reading},
    {"bookorbit_stats", Family::Reading},
    {"dictionary_history", Family::Reading},
    {"crossink-settings", Family::Settings},
    {"settings.", Family::Settings},
    {"state.", Family::Settings},
    {"language.", Family::Settings},
    {"wifi.", Family::Settings},
    {"opds.", Family::Settings},
    {"koreader.", Family::Settings},
    {"bookorbit.json", Family::Settings},
    {"ttf-rendering", Family::Settings},
    {"wallclock", Family::Settings},
    {"backups/", Family::Settings},
    {"bookorbit_", Family::Cache},
    {"library", Family::Cache},
    {"home_carousel", Family::Cache},
    {"sleep", Family::Cache},
    {"fileindex", Family::Cache},
    {"font-catalog", Family::Cache},
    {"asset-", Family::Cache},
};

bool startsWith(const char* text, const char* prefix) { return strncmp(text, prefix, strlen(prefix)) == 0; }

// A book's own folder holds its cache, and beside it the files that are not rebuilt.
Family inBookFolder(const char* rest) {
  const char* file = strchr(rest, '/');
  if (!file) return Family::Cache;
  ++file;
  return startsWith(file, "progress") || startsWith(file, "stats") || startsWith(file, "bookorbit_") ||
                 startsWith(file, "dictionary_history")
             ? Family::Reading
             : Family::Cache;
}

Slot& slot(const Family family) {
  const auto index = static_cast<size_t>(family);
  return slots[index < FAMILIES ? index : static_cast<size_t>(Family::Other)];
}
}  // namespace

const char* name(const Family family) {
  const auto index = static_cast<size_t>(family);
  return index < FAMILIES ? NAMES[index] : "?";
}

Family familyOf(const char* path) {
  if (!path) return Family::Other;
  constexpr char ROOT[] = ORBITINK_DATA_DIR "/";
  if (!startsWith(path, ROOT)) return Family::Transfer;
  const char* rest = path + sizeof(ROOT) - 1;
  if (startsWith(rest, "epub_") || startsWith(rest, "txt_") || startsWith(rest, "book_")) return inBookFolder(rest);
  const auto* rule =
      std::find_if(std::begin(RULES), std::end(RULES), [rest](const Rule& r) { return startsWith(rest, r.prefix); });
  return rule != std::end(RULES) ? rule->family : Family::Other;
}

void fileWritten(const Family family) { slot(family).files.fetch_add(1, std::memory_order_relaxed); }

void written(const Family family, const size_t bytes) {
  slot(family).calls.fetch_add(1, std::memory_order_relaxed);
  slot(family).bytes.fetch_add(static_cast<uint32_t>(bytes), std::memory_order_relaxed);
}

void synced(const Family family, const uint32_t times) {
  slot(family).syncs.fetch_add(times, std::memory_order_relaxed);
}

Totals totals(const Family family) {
  const Slot& from = slot(family);
  return {from.files.load(std::memory_order_relaxed), from.bytes.load(std::memory_order_relaxed),
          from.calls.load(std::memory_order_relaxed), from.syncs.load(std::memory_order_relaxed)};
}

void reset() {
  for (auto& each : slots) {
    each.files.store(0, std::memory_order_relaxed);
    each.bytes.store(0, std::memory_order_relaxed);
    each.calls.store(0, std::memory_order_relaxed);
    each.syncs.store(0, std::memory_order_relaxed);
  }
}

bool describe(char* out, const size_t capacity) {
  if (capacity == 0) return false;
  out[0] = '\0';
  size_t used = 0;
  for (size_t i = 0; i < FAMILIES; ++i) {
    const Totals t = totals(static_cast<Family>(i));
    if (t.calls == 0) continue;
    const int length = snprintf(out + used, capacity - used, "%s%s=%lu/%lu/%lu/%lu", used ? " " : "", NAMES[i],
                                static_cast<unsigned long>(t.files), static_cast<unsigned long>(t.bytes),
                                static_cast<unsigned long>(t.calls), static_cast<unsigned long>(t.syncs));
    if (length < 0 || static_cast<size_t>(length) >= capacity - used) {
      out[used] = '\0';  // never a truncated number
      break;
    }
    used += static_cast<size_t>(length);
  }
  return used > 0;
}

}  // namespace metrics::card
