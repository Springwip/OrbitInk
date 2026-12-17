#pragma once

#include <FreeInkUICore.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

// Touches that arrive while a FreeInkUI screen is being redrawn. The render task
// rebuilds the screen's interaction table then, so routing has to wait; before
// this queue, such a tap was simply lost (OPDS-1 / UI-1). Taps and releases are
// kept in order and routed one per loop pass once the redraw ends.
//
// Only after the screen's first frame: before it, the finger aimed at the
// previous screen, and replaying that tap here could press something the user
// never saw. Drags (held-only frames) are not queued: a slider follows the live
// finger, not a replay. Fixed storage, no allocation; main-loop only.
//
// A replay must press what the user saw (REPLAY-1). While a redraw runs
// (routing closed), the published interaction table is still the one of the
// screen on the panel: the screen's render publishes the new table only at the
// end of renderUiApp(), just before routing reopens. So each queued tap records
// the control under its point then, and is replayed only if the rebuilt screen
// has the same control (action and value) under the same point; otherwise the
// whole gesture is dropped. And a control activates at most once per redraw:
// two taps on a toggle while e-ink is still drawing are one change of mind, not
// two flips. An activation counts for the redraw it starts too: a toggle tapped
// live, then tapped again while its own redraw draws, flips once (before this
// queue that second tap was lost, which gave the same result).
class RedrawTouchQueue {
 public:
  static constexpr uint8_t CAPACITY = 4;  // two whole taps

  // The control under a point in the published interaction table.
  struct Target {
    freeink::ui::ActionId action = freeink::ui::NO_ACTION;
    int16_t value = 0;
    bool operator==(const Target& other) const { return action == other.action && value == other.value; }
    bool operator!=(const Target& other) const { return !(*this == other); }
  };

  // The first of `actions` (the screen's tappable actions, in priority order)
  // whose published hit rect holds the point; NO_ACTION when none does.
  template <class App, size_t N>
  static Target targetAt(const App& app, const int16_t x, const int16_t y, const freeink::ui::ActionId (&actions)[N]) {
    freeink::ui::Interaction hit{};
    for (const freeink::ui::ActionId action : actions) {
      if (app.hitPublished(x, y, action, hit)) return Target{hit.action, hit.value};
    }
    return Target{};
  }

  // Screens' action ids stay below this bound (test/scripts/test_redraw_touch_queue_wiring.py;
  // in the simulator anyTarget() also fails on a published action above it).
  static constexpr freeink::ui::ActionId PROBE_ACTIONS = 16;

  // How the queue finds the control under a point: a plain function and its context, so
  // the queue's code is compiled once rather than once per screen (FLASH-42: the template
  // version cost 11.5 KB on the A4 for 12 instantiations).
  struct Lookup {
    Target (*find)(const void* context, int16_t x, int16_t y) = nullptr;
    const void* context = nullptr;
    bool lasting = false;  // context outlives the call (a screen's app), not a local lambda
    Target operator()(const int16_t x, const int16_t y) const { return find ? find(context, x, y) : Target{}; }
  };

  // Wraps any callable `Target(int16_t, int16_t)`; it must outlive the next() call.
  template <class F>
  static Lookup lookupFrom(const F& function) {
    return Lookup{&callFunction<F>, &function, false};
  }

  // The lowest-numbered action under a point, for screens wired without a
  // per-screen action list (n° 42): queue time and replay time probe the same
  // published table the same way, so "same control" keeps its meaning.
  template <class App>
  static Lookup anyTarget(const App& app) {
    return Lookup{&probeApp<App>, &app, true};
  }

  // On activity entry (or whenever the screen is replaced by another one).
  void reset() {
    head = count = 0;
    framed = false;
    wasReady = false;
    fingerDown = false;
    skipUntilRelease = false;
    redraw = 0;
    activated = false;
    activatedAt = 0;
    activatedTarget = Target{};
  }

  // Call once per loop pass with the routing state and this frame's snapshot.
  // `lookup(x, y)` returns the Target under a point in the published table
  // (usually a lambda around targetAt()). Returns true with the snapshot to
  // route now: a queued one first, in order, else the current frame. While a
  // redraw runs (ready false), taps after the first frame are queued and
  // nothing is routed.
  template <class F>
  bool next(const bool screenReady, const freeink::ui::InputSnapshot& current, freeink::ui::InputSnapshot& out,
            const F& lookup) {
    if constexpr (std::is_same<F, Lookup>::value) {
      return step(screenReady, current, out, lookup);
    } else {
      return step(screenReady, current, out, lookupFrom(lookup));
    }
  }

  // The queue itself (not a template: one copy in flash).
  bool step(const bool screenReady, const freeink::ui::InputSnapshot& current, freeink::ui::InputSnapshot& out,
            const Lookup& lookup) {
#ifdef SIMULATOR
    SimulatorProbe& probe = simulatorProbe();
    if (lookup.lasting) probe.lookup = lookup;
    const bool ready = screenReady && !probe.holdRedraw;
    probe.lastScreenReady = screenReady;
#else
    const bool ready = screenReady;
#endif
    const bool tap = admitLive(current);
    if (!ready) {
      if (wasReady && ++redraw == 0) redraw = 1;  // a new redraw: its taps share one activation budget
      wasReady = false;
      if (framed && tap) push(current, redraw, lookup);
      return false;
    }
    wasReady = true;
    framed = true;
    if (count == 0) {
      out = current;
      if (current.touchReleased) noteActivation(lookup(current.touchX, current.touchY));
#ifdef SIMULATOR
      if (tap) ++probe.routedLive;
#endif
      return tap || current.touchHeld;
    }
    if (tap) push(current, 0, lookup);  // after the redraw: no stale target to fear
    while (count > 0) {
      const Entry entry = pop();
      if (replayable(entry, lookup, out)) {
#ifdef SIMULATOR
        ++probe.replayed;
#endif
        return true;
      }
    }
    return false;
  }

  uint8_t pending() const { return count; }

#ifdef SIMULATOR
  // Simulator smoke (--redraw-touches, n° 42): holds every wired screen's routing closed as
  // if it were redrawing, and counts what the queues did, so one test reaches every screen
  // that calls next() without knowing its members.
  struct SimulatorProbe {
    bool holdRedraw = false;
    uint32_t queued = 0;
    uint32_t routedLive = 0;
    uint32_t replayed = 0;
    bool lastScreenReady = false;                               // the last caller's own routing state
    Lookup lookup;                                              // the last anyTarget() caller's, for finding a control
    freeink::ui::ActionId outOfRange = freeink::ui::NO_ACTION;  // a published action above PROBE_ACTIONS
  };
  static SimulatorProbe& simulatorProbe() {
    static SimulatorProbe probe;
    return probe;
  }
#endif

 private:
  struct Entry {
    freeink::ui::InputSnapshot snapshot{};
    Target target{};
    uint16_t redraw = 0;   // 0: queued after the redraw ended (seen screen = current one)
    bool checked = false;  // release already accepted with its press
  };

  static bool opensGesture(const freeink::ui::InputSnapshot& s) { return s.touchPressed && !s.touchReleased; }

  // Applies the "drop the rest of this gesture" state to an incoming frame and
  // keeps track of whether a finger is down. Returns whether it is a tap frame
  // to route or queue.
  bool admitLive(const freeink::ui::InputSnapshot& s) {
    const bool tap = s.touchPressed || s.touchReleased;
    if (!tap) return false;
    if (skipUntilRelease) {
      if (opensGesture(s)) {
        skipUntilRelease = false;  // a new contact: its release was missed, start afresh
      } else {
        if (s.touchReleased) skipUntilRelease = false;
        fingerDown = false;
        return false;
      }
    }
    fingerDown = opensGesture(s);
    return true;
  }

  template <class F>
  static Target callFunction(const void* context, const int16_t x, const int16_t y) {
    return (*static_cast<const F*>(context))(x, y);
  }

  template <class App>
  static Target probeApp(const void* context, const int16_t x, const int16_t y) {
    const App& app = *static_cast<const App*>(context);
    freeink::ui::Interaction hit{};
    for (freeink::ui::ActionId action = 1; action <= PROBE_ACTIONS; ++action) {
      if (app.hitPublished(x, y, action, hit)) return Target{hit.action, hit.value};
    }
#ifdef SIMULATOR
    // GRD-42a: an action id the probe skips could be replayed onto another control.
    for (freeink::ui::ActionId action = PROBE_ACTIONS + 1; action <= 64; ++action) {
      if (app.hitPublished(x, y, action, hit)) simulatorProbe().outOfRange = action;
    }
#endif
    return Target{};
  }

  void push(const freeink::ui::InputSnapshot& snapshot, const uint16_t redrawId, const Lookup& lookup) {
    if (count == CAPACITY) {
      // Never replay half a gesture: a release without its press, or the other
      // way round, could activate the wrong control. A finger still down drops
      // its coming release too (PTR-1).
      head = count = 0;
      skipUntilRelease = fingerDown;
      return;
    }
    Entry& entry = events[(head + count) % CAPACITY];
    entry = Entry{snapshot, lookup(snapshot.touchX, snapshot.touchY), redrawId, false};
    ++count;
#ifdef SIMULATOR
    ++simulatorProbe().queued;
#endif
  }

  Entry pop() {
    const Entry entry = events[head];
    head = static_cast<uint8_t>((head + 1) % CAPACITY);
    --count;
    return entry;
  }

  // Same control under the point now as when the user tapped, and no earlier
  // replay of this redraw already activated it.
  bool sameTarget(const Entry& entry, const Lookup& lookup) const {
    return lookup(entry.snapshot.touchX, entry.snapshot.touchY) == entry.target;
  }

  // Sets `out` and returns true when something must be routed for `entry`.
  bool replayable(const Entry& entry, const Lookup& lookup, freeink::ui::InputSnapshot& out) {
    out = entry.snapshot;
    if (entry.checked) return true;
    Entry* release = nullptr;
    if (opensGesture(entry.snapshot) && count > 0 && events[head].snapshot.touchReleased &&
        !events[head].snapshot.touchPressed) {
      release = &events[head];
    }
    // Queued during the redraw in which the control was activated (a replay), or
    // during the next one (the redraw that activation starts).
    const bool repeated = activated && entry.redraw != 0 && static_cast<uint16_t>(entry.redraw - activatedAt) <= 1 &&
                          entry.target == activatedTarget && entry.target.action != freeink::ui::NO_ACTION;
    const bool keep = !repeated && sameTarget(entry, lookup) && (release == nullptr || sameTarget(*release, lookup));
    if (!keep) {
      if (release != nullptr) {
        pop();  // its release goes with it
      } else if (opensGesture(entry.snapshot)) {
        skipUntilRelease = true;  // release still to come (queued later or live)
      } else if (!entry.snapshot.touchPressed) {
        // The release of a press routed live before the redraw: the router
        // still holds that contact (pressed highlight, drag grab). End it at a
        // point outside the screen, so it closes the contact (and commits a
        // slider drag, which follows the finger, not the point) without
        // activating whatever the new screen put under the finger.
        out.touchX = out.touchY = -1;
        out.longPress = false;
        return true;
      }
      return false;
    }
    if (release != nullptr) release->checked = true;
    if (entry.snapshot.touchReleased || release != nullptr) noteActivation(entry.target);
    return true;
  }

  // A release routed now (live or replayed) activates `target`; routing it lets
  // the screen redraw, which will be redraw + 1.
  void noteActivation(const Target& target) {
    activated = true;
    activatedAt = redraw;
    activatedTarget = target;
  }

  std::array<Entry, CAPACITY> events{};
  uint8_t head = 0;
  uint8_t count = 0;
  bool framed = false;
  bool wasReady = false;
  bool fingerDown = false;        // last tap frame left a contact open
  bool skipUntilRelease = false;  // rest of a dropped gesture
  uint16_t redraw = 0;            // counts redraws (routing closed periods)
  bool activated = false;         // activatedTarget is set
  uint16_t activatedAt = 0;       // redraw count when activatedTarget last activated
  Target activatedTarget{};
};
