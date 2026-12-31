#include <AppVersion.h>

// Only this translation unit receives the changing version and Git defines.
#ifndef ORBITINK_VERSION
#define ORBITINK_VERSION "dev"
#endif

#ifndef ORBITINK_GIT_SHA
#define ORBITINK_GIT_SHA "unknown"
#endif

#ifndef ORBITINK_GIT_DIRTY
#define ORBITINK_GIT_DIRTY "unknown"
#endif

#ifndef ORBITINK_SOURCE_TREE
#define ORBITINK_SOURCE_TREE "unknown"
#endif

#ifndef ORBITINK_PIOENV
#define ORBITINK_PIOENV "unknown"
#endif

#ifndef ORBITINK_SUPPORT_VERSION
#define ORBITINK_SUPPORT_VERSION "unknown"
#endif
#ifndef ORBITINK_SDK_SHA
#define ORBITINK_SDK_SHA "unknown"
#endif

namespace version_tag {
// See network/FirmwareVersionTag.h: lets another OTA slot's image name its version.
extern const char TAG[] = "ORBITINK-VERSION-V1:" ORBITINK_VERSION ";";
}  // namespace version_tag

namespace AppVersion {
const char* version() { return ORBITINK_VERSION; }
const char* versionLabel() { return "OrbitInk " ORBITINK_VERSION; }
const char* userAgent() { return "OrbitInk-ESP32-" ORBITINK_VERSION; }
const char* supportVersion() { return ORBITINK_SUPPORT_VERSION; }
const char* sdkSha() { return ORBITINK_SDK_SHA; }
const char* gitSha() { return ORBITINK_GIT_SHA; }
const char* gitDirtyFlag() { return ORBITINK_GIT_DIRTY; }
const char* sourceTree() { return ORBITINK_SOURCE_TREE; }
const char* buildEnvironment() { return ORBITINK_PIOENV; }
}  // namespace AppVersion
