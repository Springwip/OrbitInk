#!/usr/bin/env python3
"""beta.3 n° 27 (3): the Metalio E-Ink 4 Plus frontlight ceiling, now the SDK's own.

Clones the pinned SDK commit into a temporary folder, then compiles its FrontlightManager.cpp
with test/frontlight_ceiling/FrontlightCeilingTest.cpp: an SDK update that lifts the maker's
10 % limit fails here. The checkout's own SDK tree is never touched.
"""
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TEST = ROOT / "test/frontlight_ceiling"


def pinned_sdk(tmp):
    sdk = Path(tmp) / "sdk"
    pinned = subprocess.run(["git", "-C", str(ROOT), "rev-parse", "HEAD:freeink-sdk"], check=True,
                            capture_output=True, text=True).stdout.strip()
    subprocess.run(["git", "clone", "-q", "--shared", "--no-checkout", str(ROOT / "freeink-sdk"), str(sdk)],
                   check=True)
    subprocess.run(["git", "-C", str(sdk), "checkout", "-q", pinned], check=True)
    return sdk / "libs/hardware"


def main():
    with tempfile.TemporaryDirectory(prefix="frontlight-ceiling-") as tmp:
        hardware = pinned_sdk(tmp)
        exe = Path(tmp) / "frontlight_ceiling"
        args = [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra", "-fsanitize=address,undefined",
                "-DFREEINK_DEVICE_METALIO_EINK4_PLUS=1"]
        for include in (TEST / "stubs", hardware / "FrontlightManager/test/host/stubs",
                        hardware / "FrontlightManager/include", hardware / "BoardConfig/include"):
            args += ["-I", str(include)]
        subprocess.run([*args, str(TEST / "FrontlightCeilingTest.cpp"),
                        str(hardware / "FrontlightManager/src/FrontlightManager.cpp"), "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == "__main__":
    main()
