#pragma once

// beta.3 n° 25 (b): a touch controller that does not answer on the I2C bus. Field report on
// a Metalio E-Ink 4: its CST816S stopped answering (IC id 0) and came back later, and the
// firmware it ran then showed an "SD card error" instead. On the Metalio E-Ink 4 Plus
// (FT6336U at 0x38, same shared bus as the RTC and the fuel gauge) the boot runs the
// detection a second time, logs the controller's chip ID, and tells the reader that the
// touch screen was not detected: the buttons keep working. Nothing changes on the EEGO A4.
namespace TouchPresence {

// Right after gpio.begin(): second detection when the first one failed.
void checkAtBoot();

// From loop(): once the boot screen has settled, the notice is shown once.
void serviceLoop();

}  // namespace TouchPresence
