// Content keying for ClippingContentMoveTest: a book that exists on the fake card has one
// fixed content hash, wherever it sits, the way a moved file keeps its bytes.
#include <HalStorage.h>

#include "util/BookContentId.h"

std::string BookContentId::contentHash(const std::string& filePath) {
  return Storage.exists(filePath.c_str()) ? std::string(32, 'c') : std::string();
}
std::string BookContentId::bookStateDirName(const std::string&) { return ""; }
std::string BookContentId::bookStateDir(const std::string&) { return ""; }
