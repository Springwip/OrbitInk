#!/usr/bin/env python3
"""The BookOrbit scenario shards together run every scenario exactly once.

CI splits run_scenarios.py into shards (--shard K/N). A scenario left out of every shard
would silently stop running, so this checks the split for several shard counts.
"""

from __future__ import annotations

import sys
from pathlib import Path

HARNESS = Path(__file__).resolve().parents[1] / "harness"
sys.path.insert(0, str(HARNESS))
sys.path.insert(0, str(HARNESS.parent / "seed"))

import run_scenarios  # noqa: E402
from scenarios import collect  # noqa: E402


def main() -> int:
    names = sorted(collect())
    assert names, "no scenario found"
    for count in range(1, 6):
        shards = run_scenarios.shard_of(names, count)
        assert sorted(shards) == names, f"{count} shards: scenarios missing or added"
        assert set(shards.values()) <= set(range(1, count + 1)), f"{count} shards: shard out of range"
        if len(names) >= count:
            assert set(shards.values()) == set(range(1, count + 1)), f"{count} shards: an empty shard"
    print(f"ok: {len(names)} scenarios, each in exactly one shard for 1 to 5 shards")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
