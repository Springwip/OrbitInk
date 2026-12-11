#include "PluginBundle.h"

#include <DownloadFileSwap.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>

#include "PluginEvents.h"
#include "network/ProtectedPaths.h"

namespace PluginBundle {
namespace {
constexpr char JOURNAL[] = "/.crosspoint/plugin-install.txt";
constexpr size_t COPY_BUFFER = 1024;
constexpr unsigned MAX_FILES = 128;
constexpr unsigned MAX_DEPTH = 8;

std::string sibling(const std::string& path, const char* suffix) {
  const auto slash = path.rfind('/');
  return path.substr(0, slash + 1) + "." + path.substr(slash + 1) + suffix;
}
std::string backupPath(const std::string& path) { return sibling(path, ".plugin-old"); }
bool removeTree(const std::string& path) { return !Storage.exists(path.c_str()) || Storage.removeDir(path.c_str()); }

// What staging carries over and what it leaves to the download.
struct StageScope {
  Cancel cancel;
  void* context;
  const std::vector<std::string>* replaced;  // bundle files, relative to the destination
  unsigned skipped = 0;
  bool cancelled = false;
};

bool listed(const StageScope& scope, const std::string& relative) {
  return scope.replaced && std::find(scope.replaced->begin(), scope.replaced->end(), relative) != scope.replaced->end();
}

// A dictionary quick index (<stem>.qidx for <stem>.idx, <stem>.syn.qidx for <stem>.syn)
// describes the installed index; once that index is downloaded again it is stale.
bool isReplaced(const StageScope& scope, const std::string& relative) {
  if (listed(scope, relative)) return true;
  constexpr char QIDX[] = ".qidx";
  constexpr size_t QIDX_LEN = sizeof(QIDX) - 1;
  if (relative.size() <= QIDX_LEN || relative.compare(relative.size() - QIDX_LEN, QIDX_LEN, QIDX) != 0) return false;
  const std::string source = relative.substr(0, relative.size() - QIDX_LEN);
  const bool synonyms = source.size() > 4 && source.compare(source.size() - 4, 4, ".syn") == 0;
  return listed(scope, synonyms ? source : source + ".idx");
}

// One reusable heap buffer avoids a large buffer in every recursion frame.
bool copyTree(const std::string& from, const std::string& to, const std::string& relative, uint8_t* buffer,
              unsigned depth, unsigned& entries, StageScope& scope) {
  // Each failure names its step: a dictionary reinstall failed here on an EEGO A4 with
  // only "Could not stage existing bundle" to go on (2026-12-11).
  if (depth > MAX_DEPTH) {
    LOG_ERR("PLUG", "Stage: %s nests deeper than %u folders", from.c_str(), MAX_DEPTH);
    return false;
  }
  if (!Storage.mkdir(to.c_str())) {
    LOG_ERR("PLUG", "Stage: could not create %s", to.c_str());
    return false;
  }
  HalFile source = Storage.open(from.c_str());
  if (!source || !source.isDirectory()) {
    LOG_ERR("PLUG", "Stage: could not open folder %s", from.c_str());
    source.close();
    return false;
  }
  bool ok = true;
  for (HalFile file = source.openNextFile(); file; file = source.openNextFile()) {
    char name[128];
    const size_t length = file.getName(name, sizeof(name));
    if (++entries > MAX_FILES || length == 0 || length >= sizeof(name) - 1 ||
        (scope.cancel && scope.cancel(scope.context))) {
      if (entries > MAX_FILES) {
        LOG_ERR("PLUG", "Stage: %s holds more than %u entries", from.c_str(), MAX_FILES);
      } else if (length == 0 || length >= sizeof(name) - 1) {
        LOG_ERR("PLUG", "Stage: unreadable or over-long name in %s", from.c_str());
      } else {
        LOG_INF("PLUG", "Stage: cancelled in %s", from.c_str());
        scope.cancelled = true;
      }
      file.close();
      ok = false;
      break;
    }
    const std::string child = from + "/" + name;
    const std::string output = to + "/" + name;
    const std::string childRelative = relative.empty() ? std::string(name) : relative + "/" + name;
    if (file.isDirectory()) {
      file.close();
      ok = copyTree(child, output, childRelative, buffer, depth + 1, entries, scope);
    } else if (isReplaced(scope, childRelative)) {
      // The download rewrites this file. Copying it first only doubled the card writes:
      // a 2-million-entry dictionary spent minutes here on an EEGO A4 with no progress.
      file.close();
      scope.skipped++;
    } else {
      HalFile dest;
      ok = Storage.openFileForWrite("PLUG", output, dest);
      const size_t fileBytes = file.size();
      size_t copied = 0;
      while (ok && copied < fileBytes) {
        if (scope.cancel && scope.cancel(scope.context)) {
          LOG_INF("PLUG", "Stage: cancelled copying %s", child.c_str());
          scope.cancelled = true;
          ok = false;
          break;
        }
        const auto read = file.read(buffer, std::min(COPY_BUFFER, fileBytes - copied));
        if (read <= 0) {
          LOG_ERR("PLUG", "Stage: read failed in %s at %u of %u bytes", child.c_str(), static_cast<unsigned>(copied),
                  static_cast<unsigned>(fileBytes));
          ok = false;
          break;
        }
        if (dest.write(buffer, read) != static_cast<size_t>(read)) {
          // Usually a full card: staging copies the whole installed folder first.
          LOG_ERR("PLUG", "Stage: write failed to %s at %u of %u bytes", output.c_str(), static_cast<unsigned>(copied),
                  static_cast<unsigned>(fileBytes));
          ok = false;
          break;
        }
        copied += read;
      }
      const bool sourceClosed = file.close();
      const bool destClosed = dest.close();
      if (ok && (!sourceClosed || !destClosed)) {
        LOG_ERR("PLUG", "Stage: could not close %s", destClosed ? child.c_str() : output.c_str());
      }
      ok = ok && sourceClosed && destClosed;
    }
    if (!ok) break;
  }
  if (FsHelpers::directoryIterationFailed(source)) {
    LOG_ERR("PLUG", "Stage: listing %s failed", from.c_str());
    ok = false;
  }
  return source.close() && ok;
}
}  // namespace

std::string stagingPath(const std::string& destination) { return sibling(destination, ".plugin-part"); }

bool recoverPending() {
  if (!DownloadFileSwap::recover(JOURNAL)) return false;
  if (!Storage.exists(JOURNAL)) return true;
  std::string destination;
  if (!Storage.readFileToString("PLUG", JOURNAL, 240, destination) || !protectedpaths::isPluginPath(destination)) {
    LOG_ERR("PLUG", "Invalid bundle recovery journal");
    return false;
  }
  const auto backup = backupPath(destination);
  if (Storage.exists(backup.c_str())) {
    const bool ok =
        Storage.exists(destination.c_str()) ? removeTree(backup) : Storage.rename(backup.c_str(), destination.c_str());
    if (!ok) {
      LOG_ERR("PLUG", "Bundle recovery failed: %s", destination.c_str());
      return false;
    }
  }
  if (!removeTree(stagingPath(destination))) return false;
  return Storage.remove(JOURNAL);
}

bool prepare(const std::string& destination, Cancel cancel, void* context, const std::vector<std::string>* replaced) {
  if (!protectedpaths::isPluginPath(destination) || !recoverPending()) return false;
  const auto stage = stagingPath(destination);
  if (!removeTree(stage) || Storage.exists(backupPath(destination).c_str())) return false;
  if (!Storage.exists(destination.c_str())) return Storage.mkdir(stage.c_str());
  auto buffer = makeUniqueNoThrow<uint8_t[]>(COPY_BUFFER);
  if (!buffer) {
    LOG_ERR("PLUG", "OOM: bundle copy buffer");
    return false;
  }
  unsigned entries = 0;
  StageScope scope{cancel, context, replaced};
  if (copyTree(destination, stage, "", buffer.get(), 0, entries, scope)) {
    LOG_INF("PLUG", "Staged %s: %u entries, %u left to the download", destination.c_str(), entries, scope.skipped);
    return true;
  }
  if (scope.cancelled) {
    LOG_INF("PLUG", "Staging cancelled: %s", destination.c_str());
  } else {
    LOG_ERR("PLUG", "Could not stage existing bundle: %s", destination.c_str());
  }
  removeTree(stage);
  return false;
}

bool publish(const std::string& destination) {
  if (!protectedpaths::isPluginPath(destination)) return false;
  const std::string partial = std::string(JOURNAL) + ".part";
  HalFile journal;
  if (!Storage.openFileForWrite("PLUG", partial, journal)) return false;
  const bool written = journal.write(destination.data(), destination.size()) == destination.size();
  const bool closed = journal.close();
  if (!written || !closed || !DownloadFileSwap::publish(JOURNAL)) return false;
  if (Storage.exists(destination.c_str()) && !Storage.rename(destination.c_str(), backupPath(destination).c_str())) {
    recoverPending();
    return false;
  }
  if (!Storage.rename(stagingPath(destination).c_str(), destination.c_str())) {
    LOG_ERR("PLUG", "Bundle publish failed: %s", destination.c_str());
    recoverPending();
    return false;
  }
  if (!recoverPending()) LOG_ERR("PLUG", "Bundle installed; backup cleanup deferred");
  pluginevents::refreshSubscriptions();
  return true;
}
void discard(const std::string& destination) { removeTree(stagingPath(destination)); }
}  // namespace PluginBundle
