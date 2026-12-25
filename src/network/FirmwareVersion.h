#pragma once

// Orders firmware versions for the over-the-air updater: the firmware's own version against
// a GitHub release tag, and release tags against each other. Pure string logic, kept out of
// OtaUpdater.cpp (device-only) so the native test suite covers it.
namespace firmware_version {

// True when `version` has the digits-after-an-optional-'v' form compare() reads. A tag
// without it, such as the release-candidate workflow's `rc-<branch>-<hash>`, has no place
// in the order and is never offered as an update.
bool isComparable(const char* version);

// How far along the release path a version is: 1 alpha, 2 beta, 3 release candidate, 4 a
// final release (no marker). The update channels offer a release only from their own rank
// up: Stable 4, Beta 2 (betas, release candidates, finals), Alpha 1 (everything).
// A 0.y.z version without a marker (0.3.0, 0.3.1) is a beta, from OrbitInk's first numbering;
// since 2.1.0-beta.3 OrbitInk takes CrossPoint's numbers and marks every pre-release.
constexpr int RANK_ALPHA = 1;
constexpr int RANK_BETA = 2;
constexpr int RANK_FINAL = 4;
int releaseRank(const char* version);

// True for a version from OrbitInk's first numbering: every 0.y.z, and the 2.1.0 alphas,
// betas and release candidates (2.1.0-beta.3 to 2.1.0-beta.10). The current numbering starts
// at 1.0.0-rc.1, then 1.0.0 for the EEGO A4 and 2.0.0 for the Metalio 4 Plus, and never
// publishes a 2.1.0 pre-release, so compare() puts the whole first numbering before it.
bool isFirstNumbering(const char* version);

// 1 when `latest` is newer than `current`, -1 when it is older, 0 when they are the same
// release or either one is not comparable.
int compare(const char* latest, const char* current);

}  // namespace firmware_version
