#include <gtest/gtest.h>

#include <vector>

#include "network/FirmwareVersion.h"

namespace {

using firmware_version::compare;
using firmware_version::isComparable;

// Release tags carry the fork's '+bookorbit.N'; a device names itself with that '+' turned
// into '-' (scripts/git_branch.py), and a non-default device appends its suffix.
TEST(FirmwareVersionTest, OrdersFinalReleasesByTheForkCounter) {
  EXPECT_EQ(compare("v1.6.1+bookorbit.4", "1.6.1-bookorbit.3"), 1);
  EXPECT_EQ(compare("v1.6.1+bookorbit.4", "1.6.1-bookorbit.4"), 0);
  EXPECT_EQ(compare("v1.6.1+bookorbit.4", "1.6.1-bookorbit.4-x4-pro"), 0);
  EXPECT_EQ(compare("v1.6.1+bookorbit.3", "1.6.1-bookorbit.4"), -1);
  EXPECT_EQ(compare("v1.7.0+bookorbit.1", "1.6.1-bookorbit.4"), 1);
}

TEST(FirmwareVersionTest, OffersTheNextReleaseCandidateToAFinalRelease) {
  EXPECT_EQ(compare("v1.6.1+bookorbit.5-rc1", "1.6.1-bookorbit.4"), 1);
  EXPECT_EQ(compare("v1.7.0+bookorbit.1-rc1", "1.6.1-bookorbit.4-sticky"), 1);
}

TEST(FirmwareVersionTest, OrdersCandidatesOfOneReleaseByNumber) {
  EXPECT_EQ(compare("v1.6.1+bookorbit.5-rc2", "1.6.1-bookorbit.5-rc1"), 1);
  EXPECT_EQ(compare("v1.6.1+bookorbit.5-rc1", "1.6.1-bookorbit.5-rc2"), -1);
  EXPECT_EQ(compare("v1.6.1+bookorbit.5-rc2", "1.6.1-bookorbit.5-rc2"), 0);
  EXPECT_EQ(compare("v1.6.1+bookorbit.5-rc2", "1.6.1-bookorbit.5-rc2-x4-pro"), 0);
  EXPECT_EQ(compare("v1.6.1+bookorbit.5-rc10", "1.6.1-bookorbit.5-rc9-x4-classic"), 1);
  // Upstream's own candidate tags.
  EXPECT_EQ(compare("v1.5.1-rc-3", "1.5.1-rc-2"), 1);
}

TEST(FirmwareVersionTest, PutsAFinalReleaseAfterItsCandidates) {
  EXPECT_EQ(compare("v1.6.1+bookorbit.5", "1.6.1-bookorbit.5-rc3"), 1);
  EXPECT_EQ(compare("v1.6.1+bookorbit.5-rc3", "1.6.1-bookorbit.5"), -1);
  EXPECT_EQ(compare("v1.6.1", "1.6.1-rc"), 1);
}

TEST(FirmwareVersionTest, PlacesAnUnnumberedWorkflowCandidateBeforeNumberedOnes) {
  // release_candidate.yml builds name themselves <branch>-<hash>-RC.
  EXPECT_EQ(compare("v1.6.1+bookorbit.5-rc1", "1.6.1-bookorbit.5-a2b44bd-RC"), 1);
  EXPECT_EQ(compare("v1.6.1+bookorbit.5", "1.6.1-bookorbit.5-a2b44bd-RC"), 1);
}

TEST(FirmwareVersionTest, KeepsADevBuildEqualToItsRelease) {
  EXPECT_EQ(compare("v1.6.1+bookorbit.4", "1.6.1+bookorbit.4-dev+feat-bookorbit-catalog-sort-filter"), 0);
}

TEST(FirmwareVersionTest, LeavesWorkflowCandidateTagsOutOfTheOrder) {
  EXPECT_FALSE(isComparable("rc-1.6.1-bookorbit.5-a2b44bd"));
  EXPECT_FALSE(isComparable(""));
  EXPECT_FALSE(isComparable(nullptr));
  EXPECT_TRUE(isComparable("v1.6.1+bookorbit.5-rc1"));
  EXPECT_TRUE(isComparable("1.6.1-bookorbit.5-a2b44bd-RC"));
  EXPECT_EQ(compare("rc-1.6.1-bookorbit.5-a2b44bd", "1.6.1-bookorbit.4"), 0);
  EXPECT_EQ(compare("v1.6.1+bookorbit.5", "rc-1.6.1-bookorbit.5-a2b44bd"), 0);
}

// This repository numbers its own releases in a fourth segment, ahead of the base's
// '+bookorbit.N': <CrossInk version>.<own counter>+bookorbit.<base counter>. The counter keeps
// growing across base changes, and an EEGO A4 names itself with the '-eego_a4' suffix.
TEST(FirmwareVersionTest, OrdersThisRepositorysReleasesByTheFourthSegment) {
  EXPECT_EQ(compare("v2.0.0.2+bookorbit.2", "2.0.0.1-bookorbit.2-eego_a4"), 1);
  EXPECT_EQ(compare("v2.0.0.1+bookorbit.2", "2.0.0.2-bookorbit.2-eego_a4"), -1);
  EXPECT_EQ(compare("v2.0.0.2+bookorbit.2", "2.0.0.2-bookorbit.2-eego_a4"), 0);
  EXPECT_EQ(compare("v2.0.0.2+bookorbit.2", "2.0.0.2-bookorbit.2"), 0);
  // A dev build keeps the '+' and compares equal to the release it was cut from.
  EXPECT_EQ(compare("v2.0.0.1+bookorbit.2", "2.0.0.1+bookorbit.2-dev+main"), 0);
  // The base's own counter moved along with ours.
  EXPECT_EQ(compare("v2.0.0.3+bookorbit.3", "2.0.0.2-bookorbit.2-eego_a4"), 1);
  // A new base version wins over any counter of the previous one.
  EXPECT_EQ(compare("v2.0.1.4+bookorbit.1", "2.0.0.3-bookorbit.3"), 1);
  EXPECT_EQ(compare("v2.0.0.3+bookorbit.3", "2.0.1.4-bookorbit.1-eego_a4"), -1);
  // The first release with a fourth segment is newer than the three-segment one before it.
  EXPECT_EQ(compare("v2.0.0.1+bookorbit.2", "2.0.0-bookorbit.2-eego_a4"), 1);
}

TEST(FirmwareVersionTest, OffersACandidateOfTheNextFourthSegmentThenItsFinal) {
  EXPECT_EQ(compare("v2.0.0.2+bookorbit.2-rc1", "2.0.0.1-bookorbit.2-eego_a4"), 1);
  EXPECT_EQ(compare("v2.0.0.2+bookorbit.2-rc2", "2.0.0.2-bookorbit.2-rc1-eego_a4"), 1);
  EXPECT_EQ(compare("v2.0.0.2+bookorbit.2", "2.0.0.2-bookorbit.2-rc2-eego_a4"), 1);
  // A device on the final is never taken back to one of its candidates.
  EXPECT_EQ(compare("v2.0.0.2+bookorbit.2-rc2", "2.0.0.2-bookorbit.2-eego_a4"), -1);
}

// The release-list check keeps whichever listed tag compares highest, so the order has to
// hold between any two of them, not only against the installed firmware.
TEST(FirmwareVersionTest, IsAConsistentOrderAcrossReleaseTags) {
  const std::vector<const char*> ascending = {
      "v1.6.1+bookorbit.4", "v1.6.1+bookorbit.5-rc1", "v1.6.1+bookorbit.5-rc2", "v1.6.1+bookorbit.5-rc10",
      "v1.6.1+bookorbit.5", "v1.7.0+bookorbit.1-rc1", "v1.7.0+bookorbit.1",
  };
  for (size_t i = 0; i < ascending.size(); ++i) {
    for (size_t j = 0; j < ascending.size(); ++j) {
      const int expected = i == j ? 0 : (i > j ? 1 : -1);
      EXPECT_EQ(compare(ascending[i], ascending[j]), expected) << ascending[i] << " vs " << ascending[j];
    }
  }
}

// OrbitInk restarts its numbering at 0.1.0 and ships alpha, beta and rc pre-releases before
// each final release (0.1.0-alpha.1 < 0.1.0-alpha.2 < 0.1.0-beta.1 < 0.1.0-rc.1 < 0.1.0).
TEST(FirmwareVersionTest, OrdersOrbitInkPrereleasesByKindThenNumber) {
  EXPECT_EQ(compare("v0.1.0-alpha.2", "0.1.0-alpha.1-eego_a4"), 1);
  EXPECT_EQ(compare("v0.1.0-alpha.1", "0.1.0-alpha.1-eego_a4"), 0);
  EXPECT_EQ(compare("v0.1.0-alpha.1", "0.1.0-alpha.2"), -1);
  EXPECT_EQ(compare("v0.1.0-beta.1", "0.1.0-alpha.9-eego_a4"), 1);
  EXPECT_EQ(compare("v0.1.0-rc.1", "0.1.0-beta.3-eego_a4"), 1);
  EXPECT_EQ(compare("v0.1.0", "0.1.0-rc.2-eego_a4"), 1);
  EXPECT_EQ(compare("v0.1.0-alpha.3", "0.1.0-eego_a4"), -1);
  EXPECT_EQ(compare("v0.2.0-alpha.1", "0.1.0-eego_a4"), 1);
  EXPECT_EQ(compare("v0.1.0-ALPHA.2", "0.1.0-alpha.1"), 1);
  // A local build of the alpha compares equal to it.
  EXPECT_EQ(compare("v0.1.0-alpha.1", "0.1.0-alpha.1-dev+main"), 0);
}

TEST(FirmwareVersionTest, IsAConsistentOrderAcrossOrbitInkTags) {
  const std::vector<const char*> ascending = {
      "v0.1.0-alpha.1", "v0.1.0-alpha.2", "v0.1.0-alpha.10", "v0.1.0-beta.1", "v0.1.0-beta.2",
      "v0.1.0-rc.1",    "v0.1.0",         "v0.1.1-alpha.1",  "v0.1.1",        "v1.0.0",
  };
  for (size_t i = 0; i < ascending.size(); ++i) {
    for (size_t j = 0; j < ascending.size(); ++j) {
      const int expected = i == j ? 0 : (i > j ? 1 : -1);
      EXPECT_EQ(compare(ascending[i], ascending[j]), expected) << ascending[i] << " vs " << ascending[j];
    }
  }
}

}  // namespace

// The update channels filter on these ranks: Stable offers only RANK_FINAL, Beta from
// RANK_BETA up, so an alpha must never rank as a beta, a release candidate or a final.
TEST(FirmwareVersionTest, ReleaseRankOrdersTheReleasePathForTheUpdateChannels) {
  using firmware_version::releaseRank;
  EXPECT_EQ(releaseRank("0.1.0-alpha.1"), firmware_version::RANK_ALPHA);
  EXPECT_EQ(releaseRank("v0.1.0-alpha.2"), firmware_version::RANK_ALPHA);
  EXPECT_EQ(releaseRank("0.1.0-alpha.1-eego_a4"), firmware_version::RANK_ALPHA);
  EXPECT_EQ(releaseRank("0.1.0-beta.1"), firmware_version::RANK_BETA);
  EXPECT_EQ(releaseRank("0.1.0-beta.1-eego_a4"), firmware_version::RANK_BETA);
  EXPECT_EQ(releaseRank("0.1.0-rc.1"), 3);
  // Before 1.0.0, a version without a marker is a beta (the maintainer's numbering, 16/12:
  // beta.3 = 0.3.0); the final release is 1.0.0.
  EXPECT_EQ(releaseRank("0.1.0"), firmware_version::RANK_BETA);
  EXPECT_EQ(releaseRank("0.1.0-eego_a4"), firmware_version::RANK_BETA);
  EXPECT_EQ(releaseRank("v0.3.0"), firmware_version::RANK_BETA);
  EXPECT_EQ(releaseRank("0.3.1-eego_a4"), firmware_version::RANK_BETA);
  EXPECT_EQ(releaseRank("1.0.0-rc.1"), 3);
  EXPECT_EQ(releaseRank("v1.0.0"), firmware_version::RANK_FINAL);
  EXPECT_EQ(releaseRank("1.0.0-eego_a4"), firmware_version::RANK_FINAL);
  EXPECT_EQ(releaseRank("2.0.0.2-bookorbit.2"), firmware_version::RANK_FINAL);
  EXPECT_LT(releaseRank("0.2.0-alpha.1"), firmware_version::RANK_BETA);
  EXPECT_GE(releaseRank("0.1.0-rc.2"), firmware_version::RANK_BETA);
}

// From 0.3.0 each beta is a minor version (beta.3 = 0.3.0, a small fix 0.3.1), candidates are
// 1.0.0-rc.N and the final release is 1.0.0. The tags already published keep their names, so a
// device on any of them is offered the new numbering, and the order holds across both schemes.
TEST(FirmwareVersionTest, OrdersTheMinorPerBetaNumberingAfterThePublishedTags) {
  EXPECT_EQ(compare("v0.3.0", "0.1.0-beta.2-eego_a4"), 1);
  EXPECT_EQ(compare("v0.3.0", "0.1.0-alpha.1-eego_a4"), 1);
  EXPECT_EQ(compare("v0.3.1", "0.3.0-eego_a4"), 1);
  EXPECT_EQ(compare("v0.4.0", "0.3.1-metalio_eink4plus"), 1);
  EXPECT_EQ(compare("v1.0.0-rc.1", "0.5.0-eego_a4"), 1);
  EXPECT_EQ(compare("v1.0.0", "1.0.0-rc.2-eego_a4"), 1);
  EXPECT_EQ(compare("v0.1.0-beta.2", "0.3.0-eego_a4"), -1);
  const std::vector<const char*> ascending = {"v0.1.0-alpha.1", "v0.1.0-beta.1", "v0.1.0-beta.2", "v0.3.0",
                                              "v0.3.1",         "v0.4.0",        "v0.5.0",        "v1.0.0-rc.1",
                                              "v1.0.0-rc.2",    "v1.0.0"};
  for (size_t i = 0; i < ascending.size(); ++i) {
    for (size_t j = 0; j < ascending.size(); ++j) {
      const int expected = i == j ? 0 : (i > j ? 1 : -1);
      EXPECT_EQ(compare(ascending[i], ascending[j]), expected) << ascending[i] << " vs " << ascending[j];
    }
  }
}
