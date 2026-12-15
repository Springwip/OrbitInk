#!/usr/bin/env python3
"""beta.3 n° 25 (a): the SDK refuses a PCF8563 time read while its VL flag is set.

Compiles freeink-sdk/libs/hardware/Rtc/src/Rtc.cpp, as pinned by this repository, with the
SDK's host I2C stubs and test/rtc_low_voltage/RtcLowVoltageTest.cpp, then runs it. A later
SDK that dropped the VL check would let a chip that lost its time set the clock.
"""
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
HARDWARE = ROOT / "freeink-sdk/libs/hardware"
RTC = HARDWARE / "Rtc"


def main():
    with tempfile.TemporaryDirectory(prefix="rtc-vl-") as tmp:
        exe = Path(tmp) / "rtc_vl"
        args = [os.environ.get("CXX", "c++"), "-std=c++20", "-O0", "-Wall", "-Wextra",
                "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
                "-DFREEINK_DEVICE_PAPERMONO=1", "-DFREEINK_CAP_RTC=1"]
        for include in (RTC / "test/host/stubs", HARDWARE / "BatteryMonitor/test/host/stubs", RTC / "include",
                        HARDWARE / "BoardConfig/include"):
            args += ["-I", str(include)]
        subprocess.run([*args, str(RTC / "src/Rtc.cpp"), str(ROOT / "test/rtc_low_voltage/RtcLowVoltageTest.cpp"),
                        "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == "__main__":
    main()
