#!/usr/bin/env python3
"""Fail when firmware code spells an OrbitInk SD folder instead of using lib/StoragePaths.

beta.3 n° 1, lot A of the /.orbitink/ migration plan: every data folder is named once, in
lib/StoragePaths/StoragePaths.h (ORBITINK_DATA_DIR, ORBITINK_EXTRA_DIR,
ORBITINK_STATS_BACKUP_DIR, ORBITINK_DATA_DIR_NAME, ORBITINK_DATA_DIR_ALIAS_PREFIX), so
that the migration changes them in one place and no code keeps writing to the old folder.

Scans src/, lib/ and include/ (C++ sources and headers). Comment lines are ignored. A
literal that must stay (not an SD path) goes in ALLOWED with the reason.
"""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFINITIONS = "lib/StoragePaths/StoragePaths.h"
# Quoted literals that start with an OrbitInk folder (rooted or bare name), and the 8.3
# alias prefix of the data folder.
PATTERN = re.compile(r'"/?\.(crosspoint|crossink|orbitink)(?=[/"\-])|"CRO"|"ORB"')
ALLOWED = {
    # Host file of the simulator next to its SD image, never on the card.
    ("lib/DeviceSecret/DeviceSecret.cpp", ".crossink-device-secret"),
}


def is_comment(line: str) -> bool:
    stripped = line.lstrip()
    return stripped.startswith(("//", "*", "/*"))


def code_part(line: str) -> str:
    # Drop a trailing // comment that is not inside a string literal.
    in_string = False
    escaped = False
    for index, char in enumerate(line):
        if escaped:
            escaped = False
            continue
        if char == "\\":
            escaped = True
        elif char == '"':
            in_string = not in_string
        elif not in_string and line.startswith("//", index):
            return line[:index]
    return line


def main() -> int:
    files = subprocess.check_output(["git", "ls-files", "src", "lib", "include"], cwd=ROOT, text=True).split()
    problems = []
    for name in files:
        if not name.endswith((".cpp", ".h")) or name == DEFINITIONS:
            continue
        if name.startswith("lib/I18n/I18nStrings") or "/generated/" in name:
            continue
        text = (ROOT / name).read_text(encoding="utf-8", errors="replace")
        for number, line in enumerate(text.splitlines(), 1):
            if is_comment(line):
                continue
            code = code_part(line)
            for match in PATTERN.finditer(code):
                literal = code[match.start() + 1 :].split('"', 1)[0]
                if any(name == path and literal.startswith(allowed) for path, allowed in ALLOWED):
                    continue
                problems.append(f"{name}:{number}: {line.strip()}")
    if problems:
        print("SD folder spelled outside lib/StoragePaths/StoragePaths.h; use its macros:")
        print("\n".join(problems))
        return 1
    print("Storage paths OK: every OrbitInk SD folder comes from lib/StoragePaths")
    return 0


if __name__ == "__main__":
    sys.exit(main())
