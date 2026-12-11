#pragma once
#include <string>
#include <vector>

// A bundle is assembled beside its destination, retaining plugin configuration
// already in that folder. The small journal permits recovery after power loss.
// `replaced` lists the bundle's own files (relative to the destination): they are
// downloaded again, so staging does not copy the installed versions first.
namespace PluginBundle {
using Cancel = bool (*)(void*);
std::string stagingPath(const std::string& destination);
bool recoverPending();
bool prepare(const std::string& destination, Cancel cancel, void* context,
             const std::vector<std::string>* replaced = nullptr);
bool publish(const std::string& destination);
void discard(const std::string& destination);
}  // namespace PluginBundle
