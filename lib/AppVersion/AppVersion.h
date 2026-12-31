#pragma once

// PlatformIO normally supplies these through build_flags/extra_scripts. Keep
// fallbacks here so editor indexers and simulator-like tools still parse files.
namespace AppVersion {
const char* version();
const char* versionLabel();
const char* userAgent();
const char* gitSha();
const char* supportVersion();
const char* sdkSha();
const char* gitDirtyFlag();
// The Git tree of the sources, uncommitted changes included, and the PlatformIO environment:
// with them, a log line leads back to the exact code of the firmware that wrote it.
const char* sourceTree();
const char* buildEnvironment();
}  // namespace AppVersion

#ifndef ORBITINK_BUILD_ENV
#define ORBITINK_BUILD_ENV "unknown"
#endif

#ifndef ORBITINK_FIRMWARE_DEVICE_TYPE
#define ORBITINK_FIRMWARE_DEVICE_TYPE "unknown"
#endif
