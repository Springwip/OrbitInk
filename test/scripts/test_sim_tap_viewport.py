#!/usr/bin/env python3
"""Scripted simulator taps land where they are written inside the renderer viewport (n° 41).

A screen calibration wider than the design insets (beta.3 n° 9) shrinks the logical
viewport and offsets it from the panel corner. Script coordinates are viewport pixels:
with the detailed trace on, a TAP written at 100,200 must be read by the firmware at
100,200 ("input tap 100,200"), with the A4 default calibration and with 30 px on every
edge (an offset of 20 px). Before simulator package step 15 the second run read 80,180.

Usage: python3 test/scripts/test_sim_tap_viewport.py [--env eego-a4-simulator]
"""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def calibration_record(edge):
    record = bytearray(b"SC\x02" + bytes([edge] * 4) + bytes([0, 0]))
    checksum = 0
    for byte in record:
        checksum ^= byte
    return bytes(record + bytes([checksum]))


def taps(program, edge):
    with tempfile.TemporaryDirectory(prefix="orbitink-tap-viewport-") as tmp:
        work = Path(tmp)
        data = work / "fs_" / ".orbitink"
        data.mkdir(parents=True)
        (data / "crossink-settings.json").write_text(json.dumps({"diagTrace": 1, "showBootScreen": False}))
        env = {k: v for k, v in os.environ.items()
               if not k.startswith(("CROSSPOINT_SIM_", "ORBITINK_SIMULATOR_SMOKE"))}
        env.update(SDL_VIDEODRIVER="dummy", CROSSPOINT_SIM_INPUT_SCRIPT="5000:TAP:100,200;8000:QUIT")
        if edge is not None:
            calibration = work / "calibration.nvs"
            calibration.write_bytes(calibration_record(edge))
            env["ORBITINK_CALIBRATION_PATH"] = str(calibration)
        result = subprocess.run([str(program)], cwd=work, env=env, text=True, capture_output=True, timeout=60)
        out = result.stdout + result.stderr
        assert result.returncode == 0, (edge, result.returncode, out[-2000:])
        return re.findall(r"input tap (-?\d+),(-?\d+)", out)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--env", default="eego-a4-simulator")
    args = parser.parse_args()
    program = ROOT / ".pio/build" / args.env / "program"
    assert program.exists(), f"build the simulator first: pio run -e {args.env}"
    for edge in (None, 30):
        found = taps(program, edge)
        assert found == [("100", "200")], (edge, found)
        print(f"PASS {args.env} calibration {edge or 'default'}: tap read at 100,200", flush=True)


if __name__ == "__main__":
    main()
