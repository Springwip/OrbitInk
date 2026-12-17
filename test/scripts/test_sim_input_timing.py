#!/usr/bin/env python3
"""Scripted simulator input after a frozen host (beta.3 FLK-1/FLK-2).

Checks step 14 of test/integration/ci/patch_simulator_package.py on a built simulator:
  freeze     the whole process stopped (SIGSTOP) for 4 s while an event is due: the run
             passes and logs "[SIMINPUT] script delayed"
  busy       the firmware loop spins 3 s (ORBITINK_SIM_TEST_LOOP_STALL=busy): the run fails
             with exit code 86 (CPU of one frame)
  sleep      the firmware loop blocks 3 s while an event is due (sleep): exit code 86
  cap        a 14 s freeze, about 12 s of it after an event was due, is more than the
             10 s cap: exit code 86
  frames     two items at the same millisecond are reported as going to successive
             frames; an item marked '=' stays with the one before it

Usage: python3 test/scripts/test_sim_input_timing.py [--env eego-a4-simulator]
"""
import argparse
import os
from pathlib import Path
import signal
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
FAILURE = 86


def run(program, script, stall=None, freeze=None, timeout=60):
    """Runs the simulator with `script`; `freeze` = (after s, for s) stops the whole process."""
    with tempfile.TemporaryDirectory(prefix="orbitink-siminput-") as tmp:
        card = Path(tmp)
        (card / "fs_").mkdir()
        env = dict(os.environ, SDL_VIDEODRIVER="dummy", CROSSPOINT_SIM_INPUT_SCRIPT=script)
        env.pop("CROSSPOINT_SIM_SD", None)
        env.pop("GITHUB_STEP_SUMMARY", None)  # these runs fail on purpose
        if stall:
            env["ORBITINK_SIM_TEST_LOOP_STALL"] = stall
        log_path = card / "run.log"
        with open(log_path, "w") as log:
            process = subprocess.Popen([str(program)], cwd=card, env=env, stdout=log, stderr=subprocess.STDOUT)
            try:
                if freeze:
                    time.sleep(freeze[0])
                    process.send_signal(signal.SIGSTOP)
                    time.sleep(freeze[1])
                    process.send_signal(signal.SIGCONT)
                rc = process.wait(timeout=timeout)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
                rc = None
        return rc, log_path.read_text(errors="replace")


def siminput(text):
    return [line for line in text.splitlines() if "[SIMINPUT]" in line]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--env", default="eego-a4-simulator")
    parser.add_argument("--only")
    args = parser.parse_args()
    program = ROOT / ".pio/build" / args.env / "program"
    assert program.exists(), f"build the simulator first: pio run -e {args.env}"

    def case(name):
        return not args.only or args.only == name

    if case("freeze"):
        rc, text = run(program, "8000:DOWN;12000:QUIT", freeze=(5.0, 4.0))
        lines = siminput(text)
        assert rc == 0, (rc, lines, text[-3000:])
        delayed = [line for line in lines if "script delayed" in line]
        assert delayed, lines
        assert not any("FAIL" in line for line in lines), lines
        print(f"PASS {args.env} freeze: {delayed[0].strip()}", flush=True)

    if case("busy"):
        rc, text = run(program, "6000:DOWN;12000:QUIT", stall="busy:3000@5000")
        lines = siminput(text)
        assert rc == FAILURE and any("FAIL: one frame used" in line for line in lines), (rc, lines)
        print(f"PASS {args.env} busy: exit {rc}", flush=True)

    if case("sleep"):
        rc, text = run(program, "6000:DOWN;12000:QUIT", stall="sleep:3000@5000")
        lines = siminput(text)
        assert rc == FAILURE and any("FAIL: the firmware loop read no input" in line for line in lines), (rc, lines)
        print(f"PASS {args.env} sleep: exit {rc}", flush=True)

    if case("cap"):
        rc, text = run(program, "5500:DOWN;20000:QUIT", freeze=(4.0, 14.0))
        lines = siminput(text)
        assert rc == FAILURE and any("FAIL: script delay cap exceeded" in line for line in lines), (rc, lines)
        print(f"PASS {args.env} cap: exit {rc}", flush=True)

    if case("frames"):
        rc, text = run(program, "4000:DOWN:0;6000:POWER;=6000:UP;9000:QUIT")
        lines = siminput(text)
        assert rc == 0, (rc, lines)
        same = [line for line in lines if "same-ms events" in line]
        # DOWN:0 holds for 0 ms: its press and release share 4000 and are split; POWER and
        # UP (both downs at 6000, both ups at 6080) are kept together by '='.
        assert len(same) == 1 and "at 4000 ms" in same[0], same
        print(f"PASS {args.env} frames", flush=True)


if __name__ == "__main__":
    main()
