#!/usr/bin/env python3
"""Touch controller missing at boot on the Metalio 4 Plus simulator (beta.3 n° 25 b).

The simulator always has its touch screen, so CROSSINK_SIM_TOUCH_MISSING plays the two
field cases of a controller that does not answer on the I2C bus:
  answers   (unset)  the first detection succeeds; no second detection, no notice
  retry     (retry)  the second detection succeeds; no notice
  missing   (1)      both fail: "Touch screen not detected" is logged and the notice is shown
                     (buttons only), never an SD card error
The real FT6336U detection and chip ID read (SDK patch 0004) need the device.

Usage: python3 scripts/run_touch_presence_smoke_test.py [--env metalio-4plus-simulator]
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]


def boot(program, card, missing):
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", CROSSINK_SIM_FROZEN_UTC="1797325200")
    env.pop("CROSSPOINT_SIM_SD", None)
    env.pop("CROSSINK_SIM_TOUCH_MISSING", None)
    if missing:
        env["CROSSINK_SIM_TOUCH_MISSING"] = missing
    log_path = card / "boot.log"
    with open(log_path, "w") as log:
        process = subprocess.Popen([str(program)], cwd=card, env=env, stdout=log, stderr=subprocess.STDOUT)
        deadline = time.time() + 60
        try:
            while time.time() < deadline and process.poll() is None:
                text = log_path.read_text(errors="replace")
                if "[TOUCH]" in text:
                    time.sleep(6)  # the notice waits for the boot screen to settle (3 s)
                    break
                time.sleep(0.2)
        finally:
            process.terminate()
            try:
                process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                process.kill()
    return log_path.read_text(errors="replace")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--env", default="metalio-4plus-simulator")
    args = parser.parse_args()
    program = ROOT / ".pio/build" / args.env / "program"
    assert program.exists(), f"build the simulator first: pio run -e {args.env}"
    for name, missing in (("answers", None), ("retry", "retry"), ("missing", "1")):
        with tempfile.TemporaryDirectory(prefix=f"orbitink-touch-{name}-") as tmp:
            card = Path(tmp)
            (card / "fs_").mkdir()
            log = boot(program, card, missing)
            touch = [line for line in log.splitlines() if "[TOUCH]" in line]
            assert touch, "no touch detection line:\n" + log[-3000:]
            shown = "Touch screen notice shown" in log
            if name == "answers":
                assert any("Touch controller answered (chip ID" in line for line in touch), touch
                assert not any("detecting it again" in line for line in touch) and not shown, touch
            elif name == "retry":
                assert any("answered the second detection" in line for line in touch), touch
                assert not shown, touch
            else:
                assert any("Touch screen not detected" in line for line in touch), touch
                assert shown, "the notice was not shown:\n" + "\n".join(touch)
            assert "SD card initialization failed" not in log, "a touch fault must not read as an SD error"
            print(f"PASS {args.env} {name}", flush=True)


if __name__ == "__main__":
    main()
