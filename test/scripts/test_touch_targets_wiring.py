#!/usr/bin/env python3
"""The buttons of a new screen answer as soon as its frame leaves for the panel, on every reader.

MappedInputManager refuses a touch that began before the targets of the new screen went live.
Without the frame hook that puts them live early, such a reader only loses touches. The hook
once sat in a block compiled for the EEGO A4 alone, which no build and no test could notice:
this guard preprocesses ActivityManager.cpp for each reader and looks at what is left.
"""

from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "src/activities/ActivityManager.cpp"
READERS = {
    "eego_a4": ["-DFREEINK_DEVICE_EEGO_A4=1"],
    "metalio_eink4plus": ["-DFREEINK_DEVICE_METALIO_EINK4_PLUS=1", "-DORBITINK_DEVICE_METALIO_EINK4PLUS=1"],
}
BEGIN = re.compile(r"void ActivityManager::begin\(.*?\n\}", re.S)
HOOK = re.compile(r"setFrameHook\(\s*\[\]\s*\{\s*TouchRegistry::getInstance\(\)\.publish\(\);\s*\}\s*\)")


def main() -> int:
    source = re.sub(r"^\s*#\s*include.*$", "", SOURCE.read_text(), flags=re.M)
    # A board name spelled wrong would make this test blind.
    platformio = (ROOT / "platformio.ini").read_text()
    failed = False
    for reader, flags in READERS.items():
        assert all(flag in platformio for flag in flags), f"{reader}: {flags} not in platformio.ini"
        result = subprocess.run(["c++", "-E", "-P", "-x", "c++", *flags, "-"], input=source, text=True,
                                capture_output=True, check=True)
        begin = BEGIN.search(result.stdout)
        assert begin, f"{reader}: ActivityManager::begin not found"
        if not HOOK.search(begin.group(0)):
            print(f"FAIL: {reader}: the touch targets are not published when a frame leaves for the panel")
            failed = True
    if not failed:
        print("PASS: touch targets go live with the frame on every reader")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
