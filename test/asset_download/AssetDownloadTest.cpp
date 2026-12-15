#include <AssetCompanionStore.h>
#include <AssetDownloadService.h>
#include <FilePublication.h>
#include <HttpDownloader.h>
#include <HyphenationPackStore.h>
#include <Logging.h>
#include <mbedtls/sha256.h>

#include <cassert>
#include <cstring>
#include <iostream>

using namespace AssetDownloadService;
std::string response;
std::function<void()> beforeValidation;
std::function<void()> duringCompanions;
int downloads = 0;
bool cancelledTransfer = false;
HttpDownloader::DownloadError transferResult = HttpDownloader::OK;
int companionPreparations = 0;
Result companionResult = Result::Ok;
Result AssetCompanionStore::prepare(const AssetCatalog::Metadata&, const AssetCatalog::Entry&, const Endpoints&,
                                    const Callbacks&) {
  ++companionPreparations;
  if (duringCompanions) duringCompanions();
  assert(downloads == 0 || companionResult == Result::Ok);
  return companionResult;
}
HttpDownloader::DownloadError HttpDownloader::downloadToFile(const std::string& url, const std::string& destination,
                                                             ProgressCallback progress, bool*, const std::string&,
                                                             const std::string&, DownloadOptions options) {
  ++downloads;
  assert(companionPreparations > 0 && companionResult == Result::Ok);
  assert(options.transport == Transport::ESP_HTTP);
  assert(options.stageAsPart && !options.preservePartial && !options.resumePartial);
  assert(options.checkFreeSpace && options.requireBackupCleanup);
  assert(options.httpReceiveBufferSize == 1024);
  assert(options.bufferSize == 1024 && options.maxBytes == 262144 && options.maxRedirects == 2);
  assert(options.allowUrl(url, options.urlContext));
  if (options.shouldCancel && options.shouldCancel()) return ABORTED;
  if (transferResult != OK) return transferResult;
  if (response.size() != options.expectedBytes || response.size() > options.maxBytes) return HTTP_ERROR;
  std::string partial;
  if (!FilePublication::stagePath(destination, "http-download", partial)) return FILE_ERROR;
  files[partial] = response;
  if (progress) progress(response.size(), response.size());
  if (cancelledTransfer) {
    files.erase(partial);
    return ABORTED;
  }
  if (beforeValidation) beforeValidation();
  if (!options.validateWithContext(partial, options.validationContext)) {
    files.erase(partial);
    return FILE_ERROR;
  }
  return FilePublication::publish(partial.c_str(), destination.c_str(), true, options.requireBackupCleanup)
             ? OK
             : FILE_ERROR;
}
std::string digest(const std::string& bytes) {
  unsigned char result[32];
  SHA256(reinterpret_cast<const unsigned char*>(bytes.data()), bytes.size(), result);
  char out[65];
  for (size_t i = 0; i < 32; ++i) std::sprintf(out + 2 * i, "%02x", result[i]);
  return out;
}
// A minimal CPHY header (magic, version, language code); the full pack validator is
// stubbed (sourceValid) and has its own tests.
const std::string pack = std::string("CPHY\1de") + "pack bytes\n";
const std::string destination = "/.orbitink/hyphenation/hyph-de.cphyph";
void reset() {
  assetLogs.clear();
  files.clear();
  directories.clear();
  openReaders.clear();
  failRemove.clear();
  failRename.clear();
  failClose = failRead = failIteration = false;
  sourceValid = true;
  downloads = 0;
  response = pack;
  beforeValidation = {};
  duringCompanions = {};
  cancelledTransfer = false;
  transferResult = HttpDownloader::OK;
  companionPreparations = 0;
  companionResult = Result::Ok;
}
void put(const std::string& path, const std::string& bytes) {
  directories.insert(path.substr(0, path.find_last_of('/')));
  files[path] = bytes;
}
AssetCatalog::Catalog catalog() {
  AssetCatalog::Catalog result{};
  std::memset(result.revision, 'a', 40);
  result.revision[40] = 0;
  auto& entry = result.entries[0];
  std::strcpy(entry.code, "de");
  entry.bytes = pack.size();
  std::strcpy(entry.sha256, digest(pack).c_str());
  result.count = 1;
  return result;
}
void selectedAssetTests(const Endpoints& endpoints) {
  reset();
  AssetCatalog::Selection selected;
  {
    auto full = std::make_unique<AssetCatalog::Catalog>(catalog());
    static_cast<AssetCatalog::Metadata&>(selected) = *full;
    selected.entry = full->entries[0];
  }  // License/payload requests must work after releasing the parsed catalog.
  assert(download(selected, selected.entry, endpoints, false) == Result::Ok);
  Source source;
  assert(discover(selected.entry, source) == Result::Ok && source.status == Status::Current);
  assert(companionPreparations == 1 && downloads == 1);
  // A failed transfer and retry also retain a usable, independent selection.
  transferResult = HttpDownloader::HTTP_ERROR;
  assert(download(selected, selected.entry, endpoints, false) == Result::Network);
  transferResult = HttpDownloader::OK;
  assert(download(selected, selected.entry, endpoints, false) == Result::Ok);
}
void companionIdentityTests(const Endpoints& endpoints) {
  reset();
  auto cat = catalog();
  const auto original = pack + "# original source\n";
  const auto changed = pack + "# changed while licenses download\n";
  put(destination, original);
  duringCompanions = [&] { put(destination, changed); };
  // Recreating payload scratch must retain the pre-license approval identity.
  assert(download(cat, cat.entries[0], endpoints, true) == Result::Collision);
  assert(files.at(destination) == changed);
  assert(!files.count(destination + ".part"));
  duringCompanions = {};
  assert(download(cat, cat.entries[0], endpoints, true) == Result::Ok);
  assert(files.at(destination) == pack);
}
void missingSourceTests(const Endpoints& endpoints) {
  for (const bool misplaced : {false, true}) {
    reset();
    auto cat = catalog();
    // An old SD pack copied after the migration: not the folder the firmware reads.
    const std::string legacy = "/.crossink/hyphenation/hyph-de.cphyph";
    if (misplaced) put(legacy, pack);
    const auto original = files;
    Source source;
    assert(discover(cat.entries[0], source) == Result::Ok && source.status == Status::Missing);

    // A failed online fallback must preserve misplaced files and publish no
    // source. A later retry must remain possible after releasing its guard.
    transferResult = HttpDownloader::HTTP_ERROR;
    assert(download(cat, cat.entries[0], endpoints, false) == Result::Network);
    assert(files == original && downloads == 1);
    assert(discover(cat.entries[0], source) == Result::Ok && source.status == Status::Missing);
    transferResult = HttpDownloader::OK;
    assert(download(cat, cat.entries[0], endpoints, false) == Result::Ok && downloads == 2);
    assert(files.at(destination) == pack && files.size() == original.size() + 1);
    if (misplaced) assert(files.at(legacy) == pack);
    assert(discover(cat.entries[0], source) == Result::Ok && source.status == Status::Current);
    for (const auto& reader : openReaders) assert(reader.second == 0);
  }
}
void cleanupRetryTests(const Endpoints& endpoints) {
  reset();
  const auto cat = catalog();
  const auto& entry = cat.entries[0];
  const std::string backup = FilePublication::BACKUP;
  const auto old = pack + "# old\n";
  put(destination, old);
  failRemove.insert(backup);
  assert(download(cat, entry, endpoints, true) == Result::Io && downloads == 1);
  assert(files.at(destination) == pack && files.at(backup) == old);

  Source source;
  const auto publishedFiles = files;
  assert(discover(entry, source) == Result::Ok);
  assert(source.status == Status::Current && source.recoveryPending);
  assert(source.path == destination && source.sha256 == digest(pack));
  assert(files == publishedFiles);  // discovery must not attempt cleanup
  assert(download(cat, entry, endpoints, false) == Result::Io && downloads == 1);
  assert(files == publishedFiles);  // persistent fault retains both copies
  assert(discover(entry, source) == Result::Ok && source.recoveryPending);

  failRemove.clear();
  assert(download(cat, entry, endpoints, false) == Result::Ok && downloads == 2);
  assert(files.at(destination) == pack && !files.count(backup) && !files.count(destination + ".part"));
  assert(discover(entry, source) == Result::Ok);
  assert(source.status == Status::Current && !source.recoveryPending);
  for (const auto& reader : openReaders) assert(reader.second == 0);
}
void companionGateTests(const Endpoints& endpoints) {
  auto cat = catalog();
  const auto& entry = cat.entries[0];
  for (const auto failure : {Result::Cancelled, Result::Io, Result::Invalid, Result::Memory, Result::Network}) {
    reset();
    put(destination, pack + "# previous source\n");
    companionResult = failure;
    assert(download(cat, entry, endpoints, true) == failure);
    assert(companionPreparations == 1 && downloads == 0);
    assert(files.at(destination) == pack + "# previous source\n");
    assert(!files.count(destination + ".part") && !files.count(destination + ".old"));
  }
  reset();
  put(destination, pack);
  assert(download(cat, entry, endpoints, false) == Result::Ok);
  assert(companionPreparations == 1 && downloads == 1 && files.at(destination) == pack);
}

void sourceDiagnosticsTests() {
  const auto logged = [](std::string_view expected) {
    for (const auto& line : assetLogs)
      if (line.find(expected) != std::string::npos) return true;
    return false;
  };
  auto cat = catalog();
  Source source;
  reset();
  const auto rejectedName = std::string(152, 'v') + ".cphyph";
  put("/.orbitink/hyphenation/" + rejectedName, pack);
  assert(discover(cat.entries[0], source) == Result::Invalid);
  assert(logged("SD filename rejected: name=" + rejectedName));
  assert(logged("SD filename reason=filename too long length=159"));
  reset();
}

void macMetadataTests() {
  const Endpoints endpoints{"https://assets.example.invalid/base/", ""};
  const std::string appleDouble = std::string("\x00\x05\x16\x07", 4) + std::string(4092, '\0');
  auto cat = catalog();
  auto& entry = cat.entries[0];
  Source source;
  reset();
  put("/.orbitink/hyphenation/hyph-es.cphyph", std::string("CPHY\1es"));
  put("/.orbitink/hyphenation/._hyph-es.cphyph", appleDouble);
  put("/.orbitink/hyphenation/._hyph-de.cphyph.old", appleDouble);
  put("/.orbitink/hyphenation/._hyph-de.cphyph", appleDouble);
  const auto before = files;
  assert(discover(entry, source) == Result::Ok && source.status == Status::Missing);
  assert(files == before && downloads == 0);
  assert(download(cat, entry, endpoints, false) == Result::Ok && downloads == 1);
  assert(files.at(destination) == pack && files.size() == before.size() + 1);
  for (const auto& file : before) assert(files.at(file.first) == file.second);
  reset();
}

int main() {
  companionIdentityTests(Endpoints{"https://assets.example.invalid/", ""});
  selectedAssetTests(Endpoints{"https://assets.example/", ""});
  macMetadataTests();
  sourceDiagnosticsTests();
  assert(digest("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  Endpoints endpoints{"https://assets.example.invalid/base/", "https://cdn.example.invalid/approved/"};
  assert(allowUrl("https://assets.example.invalid/base/snapshots/file.cphyph", &endpoints));
  assert(allowUrl("https://cdn.example.invalid/approved/file.cphyph", &endpoints));
  for (const char* bad :
       {"http://assets.example.invalid/base/file", "https://assets.example.invalid.evil/base/file",
        "https://u@assets.example.invalid/base/file", "https://assets.example.invalid/base/../file",
        "https://assets.example.invalid/base/%2e%2e/file", "https://assets.example.invalid/base/file?q=1",
        "https://assets.example.invalid/base//file", "https://assets.example.invalid/base/./file",
        "https://assets.example.invalid/base/..", "https://assets.example.invalid/base/.",
        "https://assets.example.invalid/base/file#frag", "https://cdn.example.invalid/else/file"})
    assert(!allowUrl(bad, &endpoints));
  Endpoints empty;
  assert(!allowUrl("https://assets.example.invalid/base/file", &empty));
  auto cat = catalog();
  auto& entry = cat.entries[0];
  Source source;
  reset();
  assert(discover(entry, source) == Result::Ok && source.status == Status::Missing);
  assert(!source.recoveryPending);
  assert(download(cat, entry, empty, false) == Result::Unavailable && downloads == 0);
  struct Phases {
    bool verified = false;
    bool payloadStarted = false;
  } phases;
  Callbacks phaseCallbacks;
  phaseCallbacks.context = &phases;
  phaseCallbacks.verifying = [](void* context) { static_cast<Phases*>(context)->verified = true; };
  // Payload stage starts only after companions are prepared and before its transfer.
  phaseCallbacks.payloadStarted = [](void* context) {
    assert(companionPreparations > 0 && downloads == 0);
    static_cast<Phases*>(context)->payloadStarted = true;
  };
  assert(download(cat, entry, endpoints, false, phaseCallbacks) == Result::Ok && phases.verified);
  assert(phases.payloadStarted);
  assert(files.at(destination) == pack && !files.count(destination + ".old"));
  assert(discover(entry, source) == Result::Ok && source.status == Status::Current);
  assert(!source.recoveryPending);
  assert(source.sha256 == digest(pack));
  // A changed local pack needs an explicit overwrite.
  files[destination] += "# edited\n";
  assert(discover(entry, source) == Result::Ok && source.status == Status::Different);
  phases.payloadStarted = false;
  assert(download(cat, entry, endpoints, false, phaseCallbacks) == Result::OverwriteRequired && downloads == 1);
  assert(!phases.payloadStarted);
  assert(download(cat, entry, endpoints, true) == Result::Ok && files.at(destination) == pack);
  reset();
  put(destination, pack + "# old\n");
  std::strcpy(entry.previous, digest(files.at(destination)).c_str());
  assert(discover(entry, source) == Result::Ok && source.status == Status::Previous);
  assert(download(cat, entry, endpoints, false) == Result::Ok);
  entry.previous[0] = '\0';
  // Another file holding the same language, or a case variant of the canonical
  // name, is a collision: the service never picks one of two copies.
  reset();
  put(destination, pack);
  put("/.orbitink/hyphenation/copy.cphyph", pack);
  assert(discover(entry, source) == Result::Collision);
  assert(download(cat, entry, endpoints, true) == Result::Collision && downloads == 0);
  reset();
  put("/.orbitink/hyphenation/HYPH-DE.cphyph", pack);
  assert(discover(entry, source) == Result::Collision);
  reset();
  // An orphan backup left by a power loss between the two renames is recovered.
  put(destination + ".old", pack + "# old\n");
  assert(discover(entry, source) == Result::Ok && source.status == Status::Missing);
  assert(source.recoveryPending);
  assert(files.count(destination + ".old") && !files.count(destination));
  assert(download(cat, entry, endpoints, false) == Result::Ok && files.at(destination) == pack);
  reset();
  put(destination, pack);
  put(destination + ".old", "backup");
  failRemove.insert(destination + ".old");
  assert(download(cat, entry, endpoints, true) == Result::Ok && downloads == 1 &&
         files.at(destination + ".old") == "backup");
  reset();
  put(destination, pack + "# original\n");
  response[response.size() - 2] = 'X';
  assert(download(cat, entry, endpoints, true) == Result::Invalid && files.at(destination) == pack + "# original\n");
  reset();
  sourceValid = false;
  assert(download(cat, entry, endpoints, false) == Result::Invalid && !files.count(destination));
  reset();
  put(destination, pack);
  beforeValidation = [] { files[destination] += "# concurrent edit\n"; };
  assert(download(cat, entry, endpoints, true) == Result::Collision &&
         files.at(destination) == pack + "# concurrent edit\n");
  reset();
  put(destination, pack);
  failClose = true;
  assert(discover(entry, source) == Result::Io);
  reset();
  put(destination, pack);
  failRead = true;
  assert(discover(entry, source) == Result::Io);
  reset();
  directories.insert("/.orbitink/hyphenation");
  failIteration = true;
  assert(discover(entry, source) == Result::Io);
  reset();
  Callbacks callbacks;
  callbacks.cancelled = [](void*) { return true; };
  assert(download(cat, entry, endpoints, false, callbacks) == Result::Cancelled);
  reset();
  cancelledTransfer = true;
  assert(download(cat, entry, endpoints, false) == Result::Cancelled);
  reset();
  put(destination, pack + "# old\n");
  failRename.insert("/.orbitink/xfer/http-download/.orbitink/hyphenation/hyph-de.cphyph");
  assert(download(cat, entry, endpoints, true) == Result::Io && files.at(destination) == pack + "# old\n");
  reset();
  put(destination, pack + "# old\n");
  failRemove.insert(FilePublication::BACKUP);
  assert(download(cat, entry, endpoints, true) == Result::Io && files.at(destination) == pack);
  for (const auto& reader : openReaders) assert(reader.second == 0);
  missingSourceTests(endpoints);
  cleanupRetryTests(endpoints);
  companionGateTests(endpoints);
  std::cout << "Asset download tests passed (real SHA-256, storage fault injection, transport contract stub)\n";
}
