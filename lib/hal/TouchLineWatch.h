#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>

// Does the touch controller's interrupt line follow the finger? The maker's EEGO A4
// firmware (V1.3.0) reads GPIO9 as HIGH while the panel is touched; the SDK profile has no
// such line. This only compares the pin with what the usual polling reports, for the
// Diagnostics report: nothing else reads it, so sleep and touch behave as before.
//
// Pure counting here (natively tested); HalGPIO::update() feeds it once per main loop pass.
class TouchLineWatch {
 public:
  struct Counts {
    uint32_t touches = 0;   // contacts polling reported, Home key included
    uint32_t high = 0;      // of which the line was HIGH at least once
    uint32_t dropped = 0;   // of which it went LOW, then HIGH again under the finger
    uint32_t released = 0;  // of which it came back LOW once the finger had left
    uint32_t stray = 0;     // HIGH, then LOW again, with no contact reported
  };

  void sample(const bool lineHigh, const bool finger) {
    lineHigh_ = lineHigh;
    if (finger) {
      if (!finger_) {
        ++counts_.touches;
        seenHigh_ = wentLow_ = dropped_ = false;
        // The line may rise a pass before the poll reads the contact: not a stray.
        strayRun_ = false;
      }
      finger_ = true;
      if (!lineHigh) {
        wentLow_ = seenHigh_;
      } else if (!seenHigh_) {
        seenHigh_ = true;
        ++counts_.high;
      } else if (wentLow_ && !dropped_) {
        dropped_ = true;
        ++counts_.dropped;
      }
      return;
    }
    if (finger_) {
      finger_ = false;
      settling_ = true;
    }
    if (!lineHigh) {
      if (settling_ && seenHigh_) ++counts_.released;
      if (strayRun_) ++counts_.stray;
      settling_ = strayRun_ = seenHigh_ = false;
    } else if (!settling_) {
      strayRun_ = true;
    }
  }

  const Counts& counts() const { return counts_; }

  // Report and journal line.
  int describe(char* out, const size_t capacity) const {
    return snprintf(out, capacity, "touches=%lu high=%lu dropped=%lu released=%lu stray=%lu now=%s",
                    static_cast<unsigned long>(counts_.touches), static_cast<unsigned long>(counts_.high),
                    static_cast<unsigned long>(counts_.dropped), static_cast<unsigned long>(counts_.released),
                    static_cast<unsigned long>(counts_.stray), lineHigh_ ? "high" : "low");
  }

 private:
  Counts counts_;
  bool lineHigh_ = false;
  bool finger_ = false;
  bool seenHigh_ = false;
  bool wentLow_ = false;
  bool dropped_ = false;
  bool settling_ = true;  // a line already HIGH at the start is not a stray
  bool strayRun_ = false;
};

// The A4's watch, defined in HalGPIO.cpp (device builds of the EEGO A4 only).
const TouchLineWatch& eegoA4TouchLine();
