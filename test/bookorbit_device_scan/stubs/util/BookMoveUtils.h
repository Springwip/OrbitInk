#pragma once
#include <string>
namespace BookMoveUtils {
enum class RenameMigrationResult { Success, RolledBack, KeepRenamed, Failed };
inline RenameMigrationResult renameFilePreservingBookState(const std::string&, const std::string&) {
  return RenameMigrationResult::Failed;
}
}  // namespace BookMoveUtils
