#pragma once

#include "ReleaseJsonParser.h"

// What the over-the-air check makes of GitHub's answer, kept out of OtaUpdater.cpp
// (device-only) so the native test suite covers it.
namespace ota_release {

enum class Answer : uint8_t {
  Release,         // a 2xx answer: parse it
  NoFinalRelease,  // 404 on /releases/latest: the repository has published only pre-releases
  Failed,          // anything else (403 or 429 rate limit, 5xx): the check failed
};

// httpStatus of the release request; listed is true when the release list was requested
// (a channel that takes pre-releases), false for /releases/latest.
Answer classify(int httpStatus, bool listed);

// Keeps in `newest` the highest version of the list that is on the channel (rank at least
// minimumRank) and comparable; on a tie the earlier, more recent entry stays.
void keepNewest(ReleaseJsonParser::Release& newest, const ReleaseJsonParser::Release& candidate, int minimumRank);

}  // namespace ota_release
