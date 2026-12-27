#!/usr/bin/env python3
"""Keep the firmware from growing unnoticed: image size and static internal RAM.

scripts/check_firmware_size.py protects the space an update needs. This one protects what
was gained: scripts/firmware_budget.json holds, for each reader, the most its image and its
static internal RAM (code in IRAM, initialised and zeroed data) may take. CI refuses a build
above either ceiling.

A change that needs more raises the ceiling in the same commit and says why. A change that
frees a lot lowers it, so the gain is kept: the check asks for it from 16 KB of image or
2 KB of RAM under the ceiling.

Usage:
  python3 scripts/check_firmware_budget.py eego_a4 .pio/build/eego_a4 [--summary FILE]
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from firmware_resource_report import Elf32, regions  # noqa: E402

BUDGET = Path(__file__).with_name("firmware_budget.json")
STATIC_RAM_REGIONS = ("iram", "dram_data", "dram_bss")
# measure: (what it is, bytes under the ceiling from which it should be lowered)
MEASURES = {
    "image_bytes": ("Image", 16 * 1024),
    "static_ram_bytes": ("Static internal RAM", 2 * 1024),
}


def measure(build: Path) -> dict[str, int]:
    found = regions(Elf32(str(build / "firmware.elf")))
    return {
        "image_bytes": (build / "firmware.bin").stat().st_size,
        "static_ram_bytes": sum(found[region] for region in STATIC_RAM_REGIONS),
    }


def compare(environment: str, measured: dict[str, int], budget: dict[str, int]) -> tuple[bool, list[str]]:
    accepted = True
    lines = [f"## {environment} firmware budget", "", "| Measure | Bytes | Ceiling | Left | |", "|---|---:|---:|---:|---|"]
    for name, (label, slack) in MEASURES.items():
        left = budget[name] - measured[name]
        if left < 0:
            accepted = False
            verdict = f"over by {-left:,}: shrink it, or raise the ceiling in {BUDGET.name} and say why"
        elif left >= slack:
            verdict = f"lower the ceiling in {BUDGET.name} to keep this gain"
        else:
            verdict = "ok"
        lines.append(f"| {label} | {measured[name]:,} | {budget[name]:,} | {left:,} | {verdict} |")
    return accepted, lines


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("environment")
    parser.add_argument("build", type=Path, help="folder holding firmware.bin and firmware.elf")
    parser.add_argument("--budget", type=Path, default=BUDGET)
    parser.add_argument("--summary", default=None, help="file to append the Markdown table to")
    args = parser.parse_args(argv)

    budgets = json.loads(args.budget.read_text(encoding="utf-8"))
    if args.environment not in budgets:
        parser.error(f"no budget for {args.environment} in {args.budget}")
    accepted, lines = compare(args.environment, measure(args.build), budgets[args.environment])
    text = "\n".join(lines)
    print(text)
    if args.summary:
        with open(args.summary, "a", encoding="utf-8") as handle:
            handle.write(text + "\n\n")
    return 0 if accepted else 1


if __name__ == "__main__":
    sys.exit(main())
