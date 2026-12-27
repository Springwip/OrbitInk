#!/usr/bin/env python3
"""Count what a fixed reading session asks of the SD card, and keep it under a ceiling.

The simulator plays the same session on a new card each time, and strace counts what the
firmware reads and writes under fs_/. The simulator passes each file call straight to the
host, so files, bytes and flushes are those of the firmware. They are not SD commands: on a
reader SdFat groups or adds sectors, and nothing here says how long the card takes.

  first opening   a card that never saw the book: metadata, chapter layout, reading position
  reopening       the same card, waking in the book
  reading         the same again, with 20 page turns

scripts/card_activity_budget.json holds the ceilings. A change that needs more raises them in
the same commit and says why; one that saves the card lowers them. Needs Linux, strace and a
built simulator (docs/simulator.md).

Usage:
  python3 scripts/card_activity.py [--env eego-a4-simulator] [--summary FILE]
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUDGET = Path(__file__).with_name("card_activity_budget.json")
BOOK = ROOT / "test" / "epubs" / "font-prewarm-benchmark.epub"  # text only, about 40 pages
PAGE_TURNS = 20
SETTLE_MS = 8000  # opened, laid out and idle
TURN_MS = 1000

MEASURES = {
    "files_written": "Files opened for writing",
    "bytes_written": "Bytes written",
    "flushes": "Flushes",
    "files_changed": "Renames and removals",
    "files_read": "Files opened for reading",
    "bytes_read": "Bytes read",
}
TRACED = "openat,read,pread64,write,pwrite64,fsync,fdatasync,rename,renameat,renameat2,unlink,unlinkat"
CALL = re.compile(r"^\d+ +(\w+)\((.*)\) += (-?\d+)")
UNFINISHED = re.compile(r"^(\d+) +(\w+)\((.*) <unfinished \.\.\.>$")
RESUMED = re.compile(r"^(\d+) +<\.\.\. (\w+) resumed>(.*)$")


def calls(lines):
    """(name, arguments, result) of every call, joining those another thread interrupted."""
    waiting = {}
    for line in lines:
        cut = UNFINISHED.match(line)
        if cut:
            waiting[cut.group(1), cut.group(2)] = cut.group(3)
            continue
        rest = RESUMED.match(line)
        if rest:
            begun = waiting.pop((rest.group(1), rest.group(2)), None)
            if begun is None:
                continue
            line = f"{rest.group(1)} {rest.group(2)}({begun}{rest.group(3)}"
        call = CALL.match(line)
        if call:
            yield call.group(1), call.group(2), int(call.group(3))


def count(lines) -> dict[str, int]:
    found = dict.fromkeys(MEASURES, 0)
    for name, arguments, result in calls(lines):
        if "fs_/" not in arguments or result < 0:
            continue
        if name == "openat":
            if "O_DIRECTORY" not in arguments:
                found["files_written" if re.search(r"O_WRONLY|O_RDWR", arguments) else "files_read"] += 1
        elif name in ("write", "pwrite64"):
            found["bytes_written"] += result
        elif name in ("read", "pread64"):
            found["bytes_read"] += result
        elif name in ("fsync", "fdatasync"):
            found["flushes"] += 1
        else:
            found["files_changed"] += 1
    return found


def play(program: Path, work: Path, turns: int) -> dict[str, int]:
    data = work / "fs_" / ".orbitink"
    (work / "fs_" / "books").mkdir(parents=True, exist_ok=True)
    data.mkdir(exist_ok=True)
    if not (data / "crossink-settings.json").exists():
        shutil.copy2(BOOK, work / "fs_" / "books" / BOOK.name)
        (data / "crossink-settings.json").write_text(json.dumps({"language": "en", "showBootScreen": False}))
    # As if the reader went to sleep in the book.
    (data / "state.json").write_text(json.dumps({
        "openEpubPath": f"/books/{BOOK.name}", "lastSleepFromReader": True, "showBootScreen": False}))
    script = [f"{SETTLE_MS + i * TURN_MS}:TAP:450,400" for i in range(turns)]
    script.append(f"{SETTLE_MS + (turns + 2) * TURN_MS}:QUIT")
    env = {k: v for k, v in os.environ.items() if not k.startswith(("CROSSPOINT_SIM_", "CROSSINK_SIM_", "ORBITINK_SIM"))}
    env.update(SDL_VIDEODRIVER="dummy", CROSSPOINT_SIM_WAKE_REASON="power",
               CROSSPOINT_SIM_INPUT_SCRIPT=";".join(script))
    trace = work / "strace.txt"
    result = subprocess.run(["strace", "-f", "-y", "-s0", "-e", f"trace={TRACED}", "-o", str(trace), str(program)],
                            cwd=work, env=env, capture_output=True, text=True, errors="replace", timeout=180)
    if result.returncode != 0:
        raise RuntimeError(f"the simulator ended with {result.returncode}\n{(result.stdout + result.stderr)[-3000:]}")
    with trace.open(encoding="utf-8", errors="replace") as lines:
        return count(lines)


def session(program: Path) -> dict[str, dict[str, int]]:
    with tempfile.TemporaryDirectory(prefix="orbitink-card-activity-") as tmp:
        card = Path(tmp) / "card"
        card.mkdir()
        out = {"first opening": play(program, card, 0)}
        reread = Path(tmp) / "reread"
        shutil.copytree(card, reread)
        with ThreadPoolExecutor() as pool:
            reopening = pool.submit(play, program, card, 0)
            reading = pool.submit(play, program, reread, PAGE_TURNS)
            out["reopening"], out["reading"] = reopening.result(), reading.result()
    return out


def compare(measured: dict, budget: dict) -> tuple[bool, list[str]]:
    accepted = True
    lines = ["## SD card activity of a fixed reading session (simulator)", "",
             "| Session | Measure | Count | Ceiling | |", "|---|---|---:|---:|---|"]
    for name, counts in measured.items():
        for key, label in MEASURES.items():
            ceiling = budget[name][key]
            over = counts[key] > ceiling
            accepted = accepted and not over
            lines.append(f"| {name} | {label} | {counts[key]:,} | {ceiling:,} | {'over' if over else 'ok'} |")
    if not accepted:
        lines += ["", f"Ask less of the card, or raise the ceiling in {BUDGET.name} and say why."]
    return accepted, lines


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--env", default="eego-a4-simulator")
    parser.add_argument("--json", action="store_true", help="print the counts instead of comparing them")
    parser.add_argument("--summary", default=None, help="file to append the Markdown table to")
    args = parser.parse_args()

    measured = session(ROOT / ".pio" / "build" / args.env / "program")
    if args.json:
        print(json.dumps(measured, indent=2))
        return 0
    accepted, lines = compare(measured, json.loads(BUDGET.read_text(encoding="utf-8")))
    text = "\n".join(lines)
    print(text)
    if args.summary:
        with open(args.summary, "a", encoding="utf-8") as handle:
            handle.write(text + "\n\n")
    return 0 if accepted else 1


if __name__ == "__main__":
    sys.exit(main())
