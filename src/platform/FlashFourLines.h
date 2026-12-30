#pragma once

/**
 * Reads the flash over four data lines instead of two on the EEGO A4, from the firmware itself.
 *
 * The bootloader normally makes that choice (flash_mode in platformio.ini), but an update never
 * replaces it: installed readers would stay on two lines. The bootloader does not check the reads
 * either; here a sample of the firmware is read both ways, and two lines come back at the first
 * difference. The bootloader is left as it is, so any other firmware starts as before.
 *
 * The one lasting trace is the "quad enable" bit of the flash chip. Reads over two lines ignore it.
 *
 * Idea and first figures: Witchhunt Reader 1009a3fa (MIT), through its bootloader; no code is shared.
 */
namespace FlashFourLines {

enum class Result {
  On,
  AlreadyOn,       // the bootloader did it
  SkippedOnCrash,  // the last run crashed: this one stays on two lines
  NoMemory,
  Unsupported,  // the chip refused its quad enable bit
  Mismatch,     // the sample came back different
};

// Call once, early in setup(), from a task whose stack is in internal RAM. `afterCrash` skips it, so
// a fault it may cause cannot repeat at every start.
Result enable(bool afterCrash);

}  // namespace FlashFourLines
