#include "FirmwareVersion.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <iterator>

namespace firmware_version {
namespace {

constexpr char sanitisedForkBuildMarker[] = "-bookorbit.";
constexpr size_t VERSION_SEGMENT_COUNT = 4;

struct ParsedVersion {
  int segments[VERSION_SEGMENT_COUNT] = {0, 0, 0, 0};
  bool valid = false;
  // Which pre-release this is: OrbitInk numbers them 2.1.0-beta.3, 2.1.0-rc.1, then 2.1.0
  // (earlier: 0.1.0-alpha.1, 0.1.0-beta.1). A final release (FINAL) comes after all of them.
  int prereleaseRank = 0;
  // The number after the pre-release marker: 2 for `-rc2`, `-rc-2` or `-alpha.2`, 0 for a
  // bare `-rc` or the RC workflow's `-<hash>-RC`. Orders the pre-releases of one kind.
  int prereleaseNumber = 0;
  // A development build ("2.1.0-beta.3-dev-<branch>-<commit>-eego_a4", scripts/git_branch.py)
  // comes just before the release it is built for, so the published build is offered over it.
  bool developmentBuild = false;
  // This fork releases as <upstream version>+bookorbit.<n>, so what distinguishes two of
  // its releases lives in semver build metadata — which is defined to carry no precedence
  // and which the numeric parse below therefore stops at. Read it out separately, or every
  // release of this fork compares equal to the one already installed and the updater
  // reports a failure rather than an update. Zero for versions without it, so an upstream
  // build and a fork build of the same version still order correctly.
  int forkBuild = 0;
};

bool isDigit(const char c) { return c >= '0' && c <= '9'; }

bool startsWithNumberAfterOptionalV(const char* version) {
  if (version == nullptr) return false;
  if ((version[0] == 'v' || version[0] == 'V') && isDigit(version[1])) return true;
  return isDigit(version[0]);
}

// The counter inside semver build metadata: the first run of digits after '+'. Returns 0
// when the version carries no metadata or no digits in it. `1.4.1+bookorbit.2-tiny` yields
// 2, and the variant suffix the firmware appends to its own version is ignored.
//
// A release build names itself with that '+' replaced by '-': scripts/git_branch.py
// sanitises the version it is handed, so the firmware built for the v1.6.1+bookorbit.1 tag
// reports 1.6.1-bookorbit.1. That form has to yield the same counter, or an up-to-date
// device reads its own counter as 0 and is offered the release it already runs.
int parseForkBuild(const char* version) {
  if (version == nullptr) return 0;
  const char* p = strchr(version, '+');
  if (p == nullptr) p = strstr(version, sanitisedForkBuildMarker);
  if (p == nullptr) return 0;
  while (*p != '\0' && !isDigit(*p)) ++p;
  int value = 0;
  while (isDigit(*p)) {
    value = value * 10 + (*p - '0');
    ++p;
  }
  return value;
}

// Pre-release kinds in the order they ship (RANK_ALPHA, RANK_BETA and RANK_FINAL are in the
// header). FINAL is a version with no marker.
constexpr int RANK_RC = 3;
static_assert(RANK_ALPHA < RANK_BETA && RANK_BETA < RANK_RC && RANK_RC < RANK_FINAL, "release order");

struct PrereleaseMarker {
  const char* word;  // lower case, without the leading '-'
  size_t length;
  int rank;
};

constexpr PrereleaseMarker PRERELEASE_MARKERS[] = {
    {"alpha", 5, RANK_ALPHA},
    {"beta", 4, RANK_BETA},
    {"rc", 2, RANK_RC},
};

char lower(const char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; }

bool matchesWord(const char* p, const PrereleaseMarker& marker) {
  for (size_t i = 0; i < marker.length; ++i) {
    if (p[i] == '\0' || lower(p[i]) != marker.word[i]) return false;
  }
  return true;
}

// The first "-alpha", "-beta" or "-rc" in `version`, in either case: sets `marker` to its
// '-' and returns its rank, or returns RANK_FINAL when there is none.
int findPrerelease(const char* version, const char** marker, size_t* wordLength) {
  if (version == nullptr) return RANK_FINAL;
  for (const char* p = version; *p != '\0'; ++p) {
    if (*p != '-') continue;
    const auto* const end = std::end(PRERELEASE_MARKERS);
    const auto* const found = std::find_if(std::begin(PRERELEASE_MARKERS), end, [p](const PrereleaseMarker& candidate) {
      return matchesWord(p + 1, candidate);
    });
    if (found != end) {
      *marker = p;
      *wordLength = found->length;
      return found->rank;
    }
  }
  return RANK_FINAL;
}

// Reads the digits right after a pre-release marker, past one '-' or '.' separator, so that
// `-rc2`, `-rc-2`, `-rc.2` and `-alpha.2` all yield 2. The device suffix of a release build
// (`1.6.1-bookorbit.5-rc2-x4-pro`) stops the run.
int parsePrereleaseNumber(const char* marker, const size_t wordLength) {
  const char* p = marker + 1 + wordLength;
  if (*p == '-' || *p == '.') ++p;
  int value = 0;
  while (isDigit(*p)) {
    value = value * 10 + (*p - '0');
    ++p;
  }
  return value;
}

ParsedVersion parseVersion(const char* version) {
  ParsedVersion parsed;
  if (!startsWithNumberAfterOptionalV(version)) return parsed;

  const char* p = version;
  if (p[0] == 'v' || p[0] == 'V') ++p;

  size_t segmentIndex = 0;
  while (segmentIndex < VERSION_SEGMENT_COUNT) {
    if (!isDigit(*p)) return parsed;

    int value = 0;
    while (isDigit(*p)) {
      value = value * 10 + (*p - '0');
      ++p;
    }
    parsed.segments[segmentIndex] = value;
    ++segmentIndex;

    if (*p != '.') break;
    ++p;
  }

  parsed.valid = true;
  const char* marker = nullptr;
  size_t wordLength = 0;
  parsed.prereleaseRank = findPrerelease(version, &marker, &wordLength);
  if (marker != nullptr) parsed.prereleaseNumber = parsePrereleaseNumber(marker, wordLength);
  parsed.forkBuild = parseForkBuild(version);
  parsed.developmentBuild = strstr(version, "-dev-") != nullptr;
  return parsed;
}

bool isFirstNumbering(const ParsedVersion& parsed) {
  if (parsed.segments[0] == 0) return true;
  return parsed.segments[0] == 2 && parsed.segments[1] == 1 && parsed.segments[2] == 0 && parsed.segments[3] == 0 &&
         parsed.prereleaseRank != RANK_FINAL;
}

}  // namespace

bool isFirstNumbering(const char* version) {
  const ParsedVersion parsed = parseVersion(version);
  return parsed.valid && isFirstNumbering(parsed);
}

bool isComparable(const char* version) { return parseVersion(version).valid; }

int releaseRank(const char* version) {
  const char* marker = nullptr;
  size_t wordLength = 0;
  const int rank = findPrerelease(version, &marker, &wordLength);
  // OrbitInk's first numbering (16/12, replaced by CrossPoint's 2.x on 17/12) made each beta a
  // minor version before 1.0.0 (0.3.0, a small fix 0.3.1): without a marker, a 0.y.z version
  // is a beta, not a final release, so a device on one stays on the Beta channel and a channel
  // that wants finals does not take it. From 2.1.0-beta.3 every beta and candidate has a marker.
  if (rank == RANK_FINAL) {
    const ParsedVersion parsed = parseVersion(version);
    if (parsed.valid && parsed.segments[0] == 0) return RANK_BETA;
  }
  return rank;
}

int compare(const char* latestVersion, const char* currentVersion) {
  const ParsedVersion latest = parseVersion(latestVersion);
  const ParsedVersion current = parseVersion(currentVersion);
  if (!latest.valid || !current.valid) return 0;

  // The first numbering (see isFirstNumbering) comes before the current one, whatever the digits.
  const bool latestFirst = isFirstNumbering(latest);
  const bool currentFirst = isFirstNumbering(current);
  if (latestFirst != currentFirst) return latestFirst ? -1 : 1;

  for (size_t i = 0; i < VERSION_SEGMENT_COUNT; ++i) {
    if (latest.segments[i] != current.segments[i]) {
      return latest.segments[i] > current.segments[i] ? 1 : -1;
    }
  }

  // Same upstream version: this fork's own release counter decides (see ParsedVersion).
  if (latest.forkBuild != current.forkBuild) return latest.forkBuild > current.forkBuild ? 1 : -1;

  // Same release: alpha before beta before rc before the final build, and within one kind a
  // later number after an earlier one. The updater only installs what compares newer, so a
  // device on 0.1.0 is never offered 0.1.0-rc.2, nor one on 0.1.0-beta.1 offered an alpha.
  if (latest.prereleaseRank != current.prereleaseRank) {
    return latest.prereleaseRank > current.prereleaseRank ? 1 : -1;
  }
  if (latest.prereleaseRank != RANK_FINAL && latest.prereleaseNumber != current.prereleaseNumber) {
    return latest.prereleaseNumber > current.prereleaseNumber ? 1 : -1;
  }
  if (latest.developmentBuild != current.developmentBuild) return current.developmentBuild ? 1 : -1;
  return 0;
}

}  // namespace firmware_version
