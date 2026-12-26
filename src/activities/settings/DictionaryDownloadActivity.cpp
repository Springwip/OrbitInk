#include "DictionaryDownloadActivity.h"

#include <HalStorage.h>
#include <Logging.h>
#include <ZipFile.h>

#include "util/Dictionary.h"
#include "util/DictionaryRegistry.h"

#ifndef DICTIONARY_DOWNLOAD_BASE_URL
#define DICTIONARY_DOWNLOAD_BASE_URL "https://springwip.github.io/OrbitInk-Assets/dictionaries/"
#endif

namespace {
using DownloadCatalog::Edition;
// The .idx comes last: a folder without it is not offered as a dictionary.
constexpr const char* FILES[] = {".dict.dz", ".syn", ".syn.oft", ".idx.oft", ".ifo", ".txt", ".idx"};
constexpr size_t UNPACK_CHUNK = 16384;

// Kept beside an installed dictionary: the digest of its archive, which tells a replaced one apart.
std::string digestPath(const std::string& root, const std::string& name) {
  return root + "/" + name + "/" + name + ".sha256";
}
}  // namespace

DictionaryDownloadActivity::DictionaryDownloadActivity(GfxRenderer& renderer, MappedInputManager& input)
    : CatalogDownloadActivity("DictionaryDownload", renderer, input,
                              {StrId::STR_DICTIONARY, StrId::STR_DOWNLOAD_DICTIONARY, "dictionaries", ".zip",
                               DICTIONARY_DOWNLOAD_BASE_URL, "ORBITINK_SIM_DICTIONARY_BASE_URL"}) {}

std::string DictionaryDownloadActivity::folder() {
  dictionaryRegistry.discover();
  std::string root = dictionaryRegistry.root();
  dictionaryRegistry.clear();
  return root.empty() ? "/dictionaries" : root;
}

CatalogDownloadActivity::Installed DictionaryDownloadActivity::installed(const std::string& root,
                                                                         const Edition& edition) {
  if (!Storage.exists((root + "/" + edition.name + "/" + edition.name + ".idx").c_str())) return Installed::No;
  // Without a digest, the dictionary was installed by an older version or copied by hand.
  return replacedSince(digestPath(root, edition.name), edition) ? Installed::Older : Installed::Yes;
}

void DictionaryDownloadActivity::discard(const std::string& root, const Edition& edition) {
  const std::string staging = root + "/." + edition.name;
  if (Storage.exists(staging.c_str())) Storage.removeDir(staging.c_str());
}

StrId DictionaryDownloadActivity::place(const std::string& archive, const std::string& root, const Edition& edition) {
  const std::string& name = edition.name;
  // A hidden folder is never listed as a dictionary: a power cut here leaves nothing half usable.
  const std::string staging = root + "/." + name;
  const std::string target = root + "/" + name;
  showBusy(StrId::STR_ASSET_INSTALLING);
  if (Storage.exists(staging.c_str()) && !Storage.removeDir(staging.c_str())) return StrId::STR_LANGUAGE_IO_ERROR;
  if (!Storage.mkdir(staging.c_str())) return StrId::STR_LANGUAGE_IO_ERROR;
  for (const char* extension : FILES) {
    const std::string entry = name + extension;
    size_t total = 0;
    ZipFileStreamReader reader;
    HalFile out;
    if (!ZipFile(archive).getInflatedFileSize((name + "/" + entry).c_str(), &total) ||
        !reader.begin(archive, (name + "/" + entry).c_str(), UNPACK_CHUNK) ||
        !Storage.openFileForWrite("DICTDL", staging + "/" + entry, out)) {
      LOG_ERR("DICTDL", "Cannot unpack %s", entry.c_str());
      return StrId::STR_LANGUAGE_IO_ERROR;
    }
    auto status = ZipStreamStatus::More;
    while (status == ZipStreamStatus::More && !pollCancel()) {
      status = reader.pump(out, UNPACK_CHUNK);
      progress(reader.produced(), total);
      delay(1);
    }
    const bool closed = out.close();
    if (cancelled()) return StrId::STR_CANCEL;
    if (status != ZipStreamStatus::Done || reader.produced() != total || !closed) {
      LOG_ERR("DICTDL", "Unpacking %s stopped at %zu of %zu bytes", entry.c_str(), reader.produced(), total);
      return StrId::STR_LANGUAGE_IO_ERROR;
    }
  }
  // Only used to offer an update: the dictionary is complete without it.
  if (!Storage.writeFile((staging + "/" + name + ".sha256").c_str(), edition.sha256.c_str())) {
    LOG_ERR("DICTDL", "Cannot keep the digest of %s", name.c_str());
  }
  if (Storage.exists(target.c_str()) && !Storage.removeDir(target.c_str())) return StrId::STR_LANGUAGE_IO_ERROR;
  if (!Storage.rename(staging.c_str(), target.c_str())) return StrId::STR_LANGUAGE_IO_ERROR;
  Dictionary::saveGlobalDictPath((target + "/" + name).c_str());
  return StrId::STR_OK;
}
