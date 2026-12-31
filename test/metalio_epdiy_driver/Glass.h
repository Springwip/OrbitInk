#pragma once
// A model of the pixels, not of their exact optics: ink counts the pushes towards black left on
// a pixel, from 0 (white) to BLACK, which the full table reaches from white in 16 pushes.
struct Glass {
  static constexpr int BLACK = 16;
  int ink[64 * 16] = {};
  int frames = 0;     // waveforms clocked out
  int phases = 0;     // their phases
  int cutFrames = 0;  // the next ones stop a third of the way, as without data in time
  bool powered = false;
  bool supplyFails = false;
  int powerOffs = 0;
  int powerOffFailures = 0;  // the next ones do not reach the supply
  bool linesWritten = true;
  bool outOfMemory = false;
  // Runs the driver's timer if it is armed.
  bool fireTimer();
};
extern Glass glass;
