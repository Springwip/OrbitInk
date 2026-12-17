// The order of every boot image switch (beta.3 REV-w): an image older than the single data
// folder gets the old layout, and the layout comes back when the switch itself fails.

#include <gtest/gtest.h>

#include <string>

#include "BootImageSwitch.h"

namespace {

std::string calls;
bool prepareOk = true;
bool switchOk = true;
const void* switchedImage = nullptr;

bool prepare(bool knows) {
  calls += knows ? "prepare(new) " : "prepare(old) ";
  return prepareOk;
}
bool switchTo(const void* image) {
  calls += "switch ";
  switchedImage = image;
  return switchOk;
}
void restore() { calls += "restore "; }

constexpr firmware_flash::BootSwitchSteps kSteps = {prepare, switchTo, restore};
const int kImage = 0;

firmware_flash::BootSwitchOutcome run(bool knows, bool prepareResult, bool switchResult) {
  calls.clear();
  prepareOk = prepareResult;
  switchOk = switchResult;
  switchedImage = nullptr;
  return firmware_flash::runBootSwitch(&kImage, knows, kSteps);
}

}  // namespace

using firmware_flash::BootSwitchOutcome;

TEST(BootImageSwitch, CancelledInstallOfAnOlderImageBringsTheDataFolderBack) {
  EXPECT_EQ(run(false, true, false), BootSwitchOutcome::SwitchFailed);
  EXPECT_EQ(calls, "prepare(old) switch restore ");
  EXPECT_EQ(switchedImage, &kImage);
}

TEST(BootImageSwitch, CancelledInstallOfANewerImageHasNothingToBringBack) {
  EXPECT_EQ(run(true, true, false), BootSwitchOutcome::SwitchFailed);
  EXPECT_EQ(calls, "prepare(new) switch ");
}

TEST(BootImageSwitch, OldLayoutNotReadyNeverSwitches) {
  EXPECT_EQ(run(false, false, true), BootSwitchOutcome::DataLayoutFailed);
  EXPECT_EQ(calls, "prepare(old) ");
}

TEST(BootImageSwitch, SwitchedImageKeepsTheLayoutItWasGiven) {
  EXPECT_EQ(run(false, true, true), BootSwitchOutcome::Switched);
  EXPECT_EQ(calls, "prepare(old) switch ");
  EXPECT_EQ(run(true, true, true), BootSwitchOutcome::Switched);
  EXPECT_EQ(calls, "prepare(new) switch ");
}
