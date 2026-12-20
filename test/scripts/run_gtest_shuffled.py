"""Run every GoogleTest binary of a native build whole, its cases in a random order.

CTest runs each discovered case in a process of its own (gtest_discover_tests), so a case
that only passes because another one ran before it, or that leaves a fault behind for the
next one, is never seen there. This runs each binary once with all its cases, shuffled, a
few times with different seeds, and names the binary and seed of any failure so it can be
replayed with --gtest_shuffle --gtest_random_seed=<seed>.

Usage: run_gtest_shuffled.py <ctest build dir> [--seeds N] [--first-seed S]
"""
import argparse
import json
import os
import random
import subprocess
import sys


def gtest_binaries(build_dir):
    listing = subprocess.run(
        ["ctest", "--test-dir", build_dir, "--show-only=json-v1"],
        check=True, capture_output=True, text=True,
    ).stdout
    binaries = {}
    for test in json.loads(listing)["tests"]:
        command = test.get("command") or []
        if not any(arg.startswith("--gtest_filter") for arg in command):
            continue  # a script or a custom main: CTest already runs it whole
        workdir = build_dir
        for prop in test.get("properties", []):
            if prop.get("name") == "WORKING_DIRECTORY":
                workdir = prop["value"]
        binaries.setdefault(command[0], workdir)
    return binaries


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("build_dir")
    parser.add_argument("--seeds", type=int, default=3)
    parser.add_argument("--first-seed", type=int, default=None,
                        help="default: random, printed so a failure can be replayed")
    args = parser.parse_args()

    first = args.first_seed if args.first_seed is not None else random.randint(1, 90000)
    seeds = [first + i for i in range(args.seeds)]
    binaries = gtest_binaries(args.build_dir)
    print(f"{len(binaries)} GoogleTest binaries, seeds {seeds}", flush=True)
    failures = []
    for binary, workdir in sorted(binaries.items()):
        for seed in seeds:
            env = dict(os.environ, GTEST_SHUFFLE="1", GTEST_RANDOM_SEED=str(seed))
            run = subprocess.run([binary], cwd=workdir, env=env, capture_output=True, text=True)
            if run.returncode != 0:
                failures.append((binary, seed))
                print(f"FAILED {binary} seed {seed} (exit {run.returncode})")
                print((run.stdout + run.stderr)[-4000:])
                break  # one seed is enough to name the binary
    if failures:
        print(f"{len(failures)} binaries depend on case order:")
        for binary, seed in failures:
            print(f"  {binary} --gtest_shuffle --gtest_random_seed={seed}")
        return 1
    print("Every binary passed in shuffled order")
    return 0


if __name__ == "__main__":
    sys.exit(main())
