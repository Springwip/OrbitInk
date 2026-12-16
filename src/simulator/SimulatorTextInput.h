#pragma once
#ifdef SIMULATOR

#include <string>

// Scripted text entry for the simulator (beta.3 n° 14, RV3-t). An input script item
// "ms:TEXT:value" types value into the keyboard open at that time and confirms it, as a
// user would. The simulator package ignores the item; this reads the same script
// (CROSSPOINT_SIM_INPUT_SCRIPT, after the package moved any after-reboot schedule there).
// Values may hold ':' but not ';' (the script's separator). A value due while no keyboard
// is open waits for the next one, in script order.
namespace simulator_text_input {

// The next due value, taken once. False when none is due.
bool takeDue(std::string& out);

}  // namespace simulator_text_input

#endif
