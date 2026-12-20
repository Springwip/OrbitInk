#pragma once
#include <string>
struct CrossPointState {
  std::string openEpubPath;
  bool saveToFile() const { return true; }
};
inline CrossPointState stateInstance;
#define APP_STATE stateInstance
