#!/usr/bin/env python3
"""Every FreeInkUI screen keeps taps made while it redraws (beta.3 n° 10 and n° 42).

A screen that routes touches through its FreeInkApp while a redraw closes routing used to
drop those taps. Each one now goes through RedrawTouchQueue::next() (directly, or through
UiAppHost::routeTouch). This guard fails when:
- a call that routes touches through a FreeInkApp (app.route) has no RedrawTouchQueue
  next() just before it, in an activity not listed in NOT_QUEUED below with its reason;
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
# Action id constants: `constexpr fui::ActionId ACTION_X = ...;` (or uint16_t, as some screens
# declare them).
ACTION_ID = re.compile(r"constexpr\s+(?:[\w:]+::)?(?:ActionId|uint16_t)\s+(ACTION_\w+)\s*=\s*([^;]+);")
NOT_QUEUED_MARK = "not queued:"  # a comment just above a route() that must act at once
# TQ-o: the only route() calls allowed to bypass the queue, each with a "not queued:"
# comment just above it. Any other direct route() is reported, marked or not.
DIRECT_ROUTES = {
    "src/activities/home/FileBrowserActivity.cpp":
        "a synthetic release that ends the touched row's contact, not a tap",
}
QUEUE_CALL = re.compile(r"\bredrawTouches_?\.next\(")
ROUTE_WINDOW = 25  # lines between a screen's next() and the route() of the snapshot it returns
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
            continue
        # GRD-42b: every route() call, not just one per file, follows a next().
        lines = text.splitlines()
        for number, line in enumerate(lines):
            if not ROUTE.search(line):
                continue
            if any(NOT_QUEUED_MARK in previous for previous in lines[max(0, number - 3):number]):
                if rel not in DIRECT_ROUTES:
                    problems.append(f"{rel}:{number + 1}: direct app.route() marked \"not queued\" "
                                    "but not listed in DIRECT_ROUTES")
                continue
            if not any(QUEUE_CALL.search(previous) for previous in lines[max(0, number - ROUTE_WINDOW):number]):
                problems.append(f"{rel}:{number + 1}: app.route() without a RedrawTouchQueue next() before it")
    for rel in DIRECT_ROUTES:
        if NOT_QUEUED_MARK not in (ROOT / rel).read_text():
            problems.append(f"{rel}: listed in DIRECT_ROUTES but has no \"not queued:\" route")
    for rel in NOT_QUEUED:
        if not (ROOT / rel).exists():
            problems.append(f"{rel}: listed in NOT_QUEUED but missing")

    bound = probe_bound()
    sources = [p for p in sorted(SRC.rglob("*")) if p.suffix in (".h", ".cpp")]
    # GRD-42a: ids written as sums (ACTION_USER + 1) are evaluated too; a name resolves in
    # its own file first, then anywhere it has a single value.
    definitions = {path: ACTION_ID.findall(path.read_text()) for path in sources}
    literal: dict[str, set[int]] = {"NO_ACTION": {0}}
    for found in definitions.values():
        for name, expression in found:
            if expression.strip().isdigit():
                literal.setdefault(name, set()).add(int(expression))

    def evaluate(expression: str, local: dict[str, str], depth: int = 0) -> int | None:
        total = 0
        for term in expression.split("+"):
            term = term.strip().split("::")[-1]
            if term.isdigit():
                total += int(term)
            elif term in local and depth < 8:
                value = evaluate(local[term], local, depth + 1)
                if value is None:
                    return None
                total += value
            elif len(literal.get(term, ())) == 1:
                total += next(iter(literal[term]))
            else:
                return None
        return total

    for path, found in definitions.items():
        local = dict(found)
        for name, expression in found:
            value = evaluate(expression, local)
            if value is None:
                problems.append(f"{path.relative_to(ROOT)}: cannot evaluate {name} = {expression.strip()}")
            elif value > bound:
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
