#!/usr/bin/env python3
"""Every screen's FreeInkApp handler table must hold all the actions it registers.

FreeInkApp<MaxInteractions, MaxHandlers>::on() drops a handler past MaxHandlers and only
raises a flag, so a control whose handler was dropped is drawn but does nothing when
tapped. The OrbitInk Library shipped that way in 0.1.0-alpha.1: six actions in a table of
four, so its navigation bar and its empty-state button were dead.

The capacities are the two of src/components/UiAppSizes.h. For each activity header that
declares `using UiApp = ScreenUiApp` (or DenseUiApp), this counts the distinct actions passed
to `app.on(...)` in the activity's .cpp files (the header's stem and any `<Stem>*.cpp` split
such as SettingsR3.cpp) and fails when the handler table is smaller. It also fails when a
screen brings a size of its own back: each one compiles the screen code again.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SIZES = ROOT / "src/components/UiAppSizes.h"
SIZE = re.compile(r"using\s+(\w+)\s*=\s*freeink::ui::FreeInkApp<\s*\d+\s*,\s*(\d+)\s*>\s*;")
OWN_SIZE = re.compile(r"\bFreeInkApp<\s*\d")
ALIAS = re.compile(r"using\s+\w*UiApp\s*=\s*(\w+)(?:::App)?\s*;")
REGISTRATION = re.compile(r"\bapp\.on\(\s*([A-Za-z_][A-Za-z0-9_:]*)\s*,")


def sources_for(header: Path) -> list[Path]:
    stem = header.stem
    found = sorted(p for p in header.parent.glob(f"{stem}*.cpp"))
    return found


def main() -> int:
    failures: list[str] = []
    checked = 0
    handlers = {name: int(count) for name, count in SIZE.findall(SIZES.read_text(encoding="utf-8"))}
    handlers["UiAppHost"] = handlers["ScreenUiApp"]
    for header in sorted((ROOT / "src").rglob("*.h")):
        text = header.read_text(encoding="utf-8")
        if header != SIZES and OWN_SIZE.search(text):
            failures.append(f"{header.relative_to(ROOT)}: use a size of {SIZES.relative_to(ROOT)}")
        match = ALIAS.search(text)
        if not match:
            continue
        capacity = handlers[match.group(1)]
        actions: set[str] = set()
        for source in sources_for(header):
            actions.update(REGISTRATION.findall(source.read_text(encoding="utf-8")))
        checked += 1
        if len(actions) > capacity:
            failures.append(f"{header.relative_to(ROOT)}: {len(actions)} actions registered "
                            f"({', '.join(sorted(actions))}) but MaxHandlers is {capacity}")
    if checked == 0:
        print("FAIL: no FreeInkApp screen found; the pattern no longer matches the sources")
        return 1
    if failures:
        for line in failures:
            print(f"FAIL: {line}")
        return 1
    print(f"OK: {checked} screens hold every action they register")
    return 0


if __name__ == "__main__":
    sys.exit(main())
