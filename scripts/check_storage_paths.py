#!/usr/bin/env python3
"""Fail when firmware code spells an OrbitInk SD folder instead of using lib/StoragePaths.

beta.3 n° 1, lot A of the /.orbitink/ migration plan: every data folder is named once, in
lib/StoragePaths/StoragePaths.h (ORBITINK_DATA_DIR, ORBITINK_EXTRA_DIR,
ORBITINK_STATS_BACKUP_DIR, ORBITINK_DATA_DIR_NAME, ORBITINK_DATA_DIR_ALIAS_PREFIX), so
that the migration changes them in one place and no code keeps writing to the old folder.

Scans src/, lib/ and include/ (C++ sources and headers): any string literal that names one
of the folders, at its start or after a slash (simulator host paths such as
"fs_/.crosspoint/x" included). Comments are ignored. A literal that must stay (not an SD
path) goes in ALLOWED with the reason.

Also scans the web portal sources in web/ (SP-2): the portal cannot include the header, so
any folder name in a page, script or style ('...', "..." or `...`) is reported; a page that
needs one must get it from the firmware (an API answer built from the macros).

Also scans the PlatformIO build files (PWR-1): a -D flag that spells a folder bypasses the
macros, as the battery log path once did and recreated the old folder after the migration.
"""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFINITIONS = "lib/StoragePaths/StoragePaths.h"
# A folder anywhere in a string literal ("fs_/.crosspoint/x" on the simulator host too, SP-1),
# a literal that is a bare folder name, and the 8.3 alias prefix of the data folder.
FOLDER = re.compile(r'(^|/)\.(crosspoint|crossink|orbitink)(?=$|[/\-])')
ALIAS = {"CRO", "ORB"}
LITERAL = re.compile(r'"((?:[^"\\]|\\.)*)"')
WEB_FOLDER = re.compile(r'(^|[/"\'`])\.(crosspoint|crossink|orbitink)(?=$|[/\-"\'`])')
WEB_SUFFIXES = (".html", ".js", ".css")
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
            for match in LITERAL.finditer(code):
                literal = match.group(1)
                if not FOLDER.search(literal) and literal not in ALIAS:
                    continue
                if any(name == path and literal.startswith(allowed) for path, allowed in ALLOWED):
                    continue
                problems.append(f"{name}:{number}: {line.strip()}")
                break
    web_files = subprocess.check_output(["git", "ls-files", "web"], cwd=ROOT, text=True).split()
    for name in web_files:
        if not name.endswith(WEB_SUFFIXES):
            continue
        text = (ROOT / name).read_text(encoding="utf-8", errors="replace")
        for number, line in enumerate(text.splitlines(), 1):
            if is_comment(line):
                continue
            if WEB_FOLDER.search(line):
                problems.append(f"{name}:{number}: {line.strip()}")
    ini_files = subprocess.check_output(["git", "ls-files", "platformio*.ini"], cwd=ROOT, text=True).split()
    for name in ini_files:
        text = (ROOT / name).read_text(encoding="utf-8", errors="replace")
        for number, line in enumerate(text.splitlines(), 1):
            if line.lstrip().startswith((";", "#")):
                continue
            if WEB_FOLDER.search(line.replace('\\"', '"')):
                problems.append(f"{name}:{number}: {line.strip()}")
    if problems:
        print("SD folder spelled outside lib/StoragePaths/StoragePaths.h; use its macros:")
        print("\n".join(problems))
        return 1
    print("Storage paths OK: every OrbitInk SD folder comes from lib/StoragePaths")
    return 0


if __name__ == "__main__":
    sys.exit(main())
