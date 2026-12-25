#pragma once

#include <string>

// The book path each EPUB cache belongs to (progress-path.bin), kept beside its progress.
namespace ProgressBookPath {
// The association is recoverable. A write failure never invalidates saved progress.
void remember(const std::string& bookPath, const std::string& cachePath);
void updateMoved(const std::string& bookPath, const std::string& cachePath);
// The book path an EPUB cache recorded, when it has a valid one.
bool recorded(const std::string& cachePath, std::string& bookPath);
}  // namespace ProgressBookPath
