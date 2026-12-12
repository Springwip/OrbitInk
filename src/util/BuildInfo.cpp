#include <AppVersion.h>

// Only this translation unit receives the changing version and Git defines.
#ifndef CROSSINK_VERSION
#define CROSSINK_VERSION "dev"
#endif

#ifndef CROSSINK_GIT_SHA
#define CROSSINK_GIT_SHA "unknown"
#endif

#ifndef CROSSINK_GIT_DIRTY
#define CROSSINK_GIT_DIRTY "unknown"
#endif

#ifndef CROSSINK_SUPPORT_VERSION
#define CROSSINK_SUPPORT_VERSION "unknown"
#endif
#ifndef CROSSINK_SDK_SHA
#define CROSSINK_SDK_SHA "unknown"
#endif

namespace version_tag {
// See network/FirmwareVersionTag.h: lets another OTA slot's image name its version.
extern const char TAG[] = "ORBITINK-VERSION-V1:" CROSSINK_VERSION ";";
}  // namespace version_tag

namespace AppVersion {
const char* version() { return CROSSINK_VERSION; }
const char* versionLabel() { return "OrbitInk " CROSSINK_VERSION; }
const char* userAgent() { return "OrbitInk-ESP32-" CROSSINK_VERSION; }
const char* supportVersion() { return CROSSINK_SUPPORT_VERSION; }
const char* sdkSha() { return CROSSINK_SDK_SHA; }
const char* gitSha() { return CROSSINK_GIT_SHA; }
const char* gitDirtyFlag() { return CROSSINK_GIT_DIRTY; }
}  // namespace AppVersion
