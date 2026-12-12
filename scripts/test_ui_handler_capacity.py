#!/usr/bin/env python3
"""Every screen's FreeInkApp handler table must hold all the actions it registers.

FreeInkApp<MaxInteractions, MaxHandlers>::on() drops a handler past MaxHandlers and only
raises a flag, so a control whose handler was dropped is drawn but does nothing when
tapped. The OrbitInk Library shipped that way in 0.1.0-alpha.1: six actions in a table of
four, so its navigation bar and its empty-state button were dead.

For each activity header that declares `using UiApp = freeink::ui::FreeInkApp<A, B>`, this
counts the distinct actions passed to `app.on(...)` in the activity's .cpp files (the
header's stem and any `<Stem>*.cpp` split such as SettingsR3.cpp) and fails when B is
smaller. A capacity that depends on a macro (`X ? a : b`) is checked at its smallest value.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ALIAS = re.compile(r"using\s+UiApp\s*=\s*freeink::ui::FreeInkApp<\s*([^,>]+?)\s*(?:,\s*([^>]+?)\s*)?>\s*;")
REGISTRATION = re.compile(r"\bapp\.on\(\s*([A-Za-z_][A-Za-z0-9_:]*)\s*,")
DEFAULT_HANDLERS = 16  # FreeInkApp.h: template <size_t MaxInteractions = 32, size_t MaxHandlers = 16>


def smallest(expression: str) -> int:
    numbers = [int(n) for n in re.findall(r"\b\d+\b", expression)]
    if not numbers:
        raise ValueError(f"cannot read a capacity from {expression!r}")
    return min(numbers)


def sources_for(header: Path) -> list[Path]:
    stem = header.stem
    found = sorted(p for p in header.parent.glob(f"{stem}*.cpp"))
    return found


def main() -> int:
    failures: list[str] = []
    checked = 0
    for header in sorted((ROOT / "src").rglob("*.h")):
        match = ALIAS.search(header.read_text(encoding="utf-8"))
        if not match:
            continue
        capacity = smallest(match.group(2)) if match.group(2) else DEFAULT_HANDLERS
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
