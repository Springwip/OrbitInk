"""Summarise OrbitInk reader timing and heap logs, keeping each capture separate."""

import argparse
import csv
import math
import re
import statistics
import sys
from collections import defaultdict
from pathlib import Path

PAGE = re.compile(r"Page render ms: preview=(\d+) fonts=(\d+) draw=(\d+) display=(\d+) total=(\d+)\b")
HEAP = re.compile(
    r"reader (enter|exit after caches): internal free=(\d+) max=(\d+); psram free=(\d+) max=(\d+) total=(\d+)\b"
)


def samples(lines):
    groups = defaultdict(list)
    for line in lines:
        page = PAGE.search(line)
        if page:
            for name, value in zip(("preview", "fonts", "draw", "display", "total"), page.groups()):
                groups["page", name, "ms"].append(int(value))
            continue
        heap = HEAP.search(line)
        if heap:
            stage, free, largest, extra, block, total = heap.groups()
            groups[stage, "internal_free", "bytes"].append(int(free))
            groups[stage, "internal_largest", "bytes"].append(int(largest))
            if int(total):
                groups[stage, "psram_free", "bytes"].append(int(extra))
                groups[stage, "psram_largest", "bytes"].append(int(block))
    return groups


def summary(values):
    ordered = sorted(values)
    n = len(ordered)
    return (n, ordered[0], statistics.median(ordered), ordered[math.ceil(0.95 * n) - 1],
            ordered[-1], values[0], values[-1])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path, help="one serial log per build and workload")
    args = parser.parse_args()
    writer = csv.writer(sys.stdout)
    writer.writerow(("file", "stage", "metric", "unit", "count", "min", "median", "p95", "max", "first", "last"))
    for path in args.logs:
        with path.open(encoding="utf-8", errors="replace") as lines:
            groups = samples(lines)
        if not groups:
            parser.error(f"{path}: no reader measurements found")
        for key, values in sorted(groups.items()):
            writer.writerow((path.name, *key, *summary(values)))


if __name__ == "__main__":
    main()
