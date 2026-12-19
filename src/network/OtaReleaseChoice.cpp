#include "OtaReleaseChoice.h"

#include "FirmwareVersion.h"

namespace ota_release {

Answer classify(const int httpStatus, const bool listed) {
  if (httpStatus >= 200 && httpStatus < 300) return Answer::Release;
  if (!listed && httpStatus == 404) return Answer::NoFinalRelease;
  return Answer::Failed;
}

void keepNewest(ReleaseJsonParser::Release& newest, const ReleaseJsonParser::Release& candidate,
                const int minimumRank) {
  if (!firmware_version::isComparable(candidate.tagName)) return;
  if (firmware_version::releaseRank(candidate.tagName) < minimumRank) return;
  if (newest.tagFound && firmware_version::compare(candidate.tagName, newest.tagName) <= 0) return;
  newest = candidate;
}

}  // namespace ota_release
