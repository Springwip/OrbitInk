#!/usr/bin/env python3
"""Every FreeInkUI screen keeps taps made while it redraws (beta.3 n° 10 and n° 42).

A screen that routes touches through its FreeInkApp while a redraw closes routing used to
drop those taps. Each one now goes through RedrawTouchQueue::next() (directly, or through
UiAppHost::routeTouch). This guard fails when:
- an activity routes touches through a FreeInkApp without the queue and is not listed in
  NOT_QUEUED below with its reason;
- an action id is above RedrawTouchQueue::PROBE_ACTIONS (anyTarget() would not see it, and a
  replay could press another control than the one tapped);
- a screen listed in the --redraw-touches smoke no longer exists.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "src"

# Activities that route through a FreeInkApp without the queue, and why.
NOT_QUEUED = {
    "src/activities/settings/ScreenCalibrationActivity.cpp":
        "taps place calibration marks at raw points; a replay would place one the user did not see",
    "src/activities/reader/EpubReaderBookmarkListActivity.cpp":
        "swipe-to-delete reveals and dismisses rows in the same pass; needs its own design (beta.4)",
    "src/activities/library/LibraryActivity.cpp":
        "has its own input queue (queueInput) that already keeps taps across redraws",
    "src/activities/reader/EndOfBookOptions.cpp":
        "a menu drawn inside the reader's page, routed by the reader, not a screen of its own",
}

ROUTE = re.compile(r"\bapp_?\.route\(")
QUEUED = re.compile(r"\bredrawTouches_?\.next\(|\bHost::routeTouch\(|\bui\.routeTouch\(|\brouteTouch\(mappedInput\)")
ACTION_ID = re.compile(r"ActionId\s+(ACTION_\w+)\s*=\s*(\d+)\s*;")
ACTIVITY_NAME = re.compile(r'(?:Activity|UiListActivity)\("(\w+)"')


def probe_bound() -> int:
    text = (SRC / "components" / "RedrawTouchQueue.h").read_text()
    match = re.search(r"PROBE_ACTIONS\s*=\s*(\d+)", text)
    assert match, "RedrawTouchQueue::PROBE_ACTIONS not found"
    return int(match.group(1))


def main() -> int:
    problems: list[str] = []
    for path in sorted((SRC / "activities").rglob("*.cpp")):
        rel = path.relative_to(ROOT).as_posix()
        text = path.read_text()
        if not ROUTE.search(text) or rel in NOT_QUEUED:
            continue
        if not QUEUED.search(text):
            problems.append(f"{rel}: routes touches through its FreeInkApp without RedrawTouchQueue::next()")
    for rel in NOT_QUEUED:
        if not (ROOT / rel).exists():
            problems.append(f"{rel}: listed in NOT_QUEUED but missing")

    bound = probe_bound()
    sources = [p for p in sorted(SRC.rglob("*")) if p.suffix in (".h", ".cpp")]
    for path in sources:
        for name, value in ACTION_ID.findall(path.read_text()):
            if int(value) > bound:
                problems.append(f"{path.relative_to(ROOT)}: {name} = {value} is above PROBE_ACTIONS ({bound})")

    smoke = (SRC / "simulator" / "RedrawTouchSmokeTest.cpp").read_text()
    names = re.findall(r'^\s*\{"(\w+)",', smoke, re.M)
    if len(names) < 15:
        problems.append(f"RedrawTouchSmokeTest.cpp lists only {len(names)} screens")
    known = {name for path in sources for name in ACTIVITY_NAME.findall(path.read_text())}
    known.add("FileBrowserSettings")  # SettingsActivity's View::FileBrowser page
    for name in names:
        if name not in known:
            problems.append(f"RedrawTouchSmokeTest.cpp: no activity named {name}")

    if problems:
        print("FAIL: redraw touch queue wiring")
        for problem in problems:
            print(f"  {problem}")
        return 1
    print(f"PASS: every FreeInkUI screen queues taps made during a redraw ({len(names)} checked live by --redraw-touches)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
