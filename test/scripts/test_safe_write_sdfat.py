#!/usr/bin/env python3
"""Cut the firmware's safe writes after every sector write, on the real SdFat, FAT32 and exFAT.

beta.3 n° 19 (SDF-2). SdFat freed a file's clusters before it erased its entry (remove(), and
truncate() to 0 for every O_TRUNC rewrite), and a cut rename leaves two entries on one chain.
A power cut could then let a later file take clusters still used by another: two files
sharing data. HalStorage::remove/rmdir now go through lib/StorageMigration/SdFatSafeRemove.h
and SdFat patches 0007/0010 write the emptied entry first.

test/safe_write_sdfat/SafeWriteCutTest.cpp runs the store save (atomic_file, the same code
as PersistableStoreBase) on an image; for every N from 0 to the sector writes of an
uninterrupted save, the save stops after N writes, then the next boot recovers, writes a
large file that takes the free clusters and saves again: no file may change under another,
every store holds the old or the new version after recovery and the last one at the end,
and fsck -n must find nothing but leaked clusters (the findings
test_storage_migration_sdfat.py tolerates).

Two mutants prove the sweep sees the defects: removals through SdFat remove(), and FAT32
without patch 0010 (truncate frees first). Each must fail at least one cut.

Usage: python3 test/scripts/test_safe_write_sdfat.py /path/to/unpatched/SdFat-2.3.1
Needs c++, mkfs.fat, fsck.fat (dosfstools) and mkfs.exfat, fsck.exfat (exfatprogs).
"""

import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


MIGRATION = load("test_storage_migration_sdfat", ROOT / "test/scripts/test_storage_migration_sdfat.py")
SOURCES = [ROOT / "test/safe_write_sdfat/SafeWriteCutTest.cpp", ROOT / "lib/Serialization/AtomicFile.cpp"]
INCLUDES = [ROOT / "lib/StorageMigration", ROOT / "lib/Serialization"]


def make_image(work, kind, program):
    image = work / f"{kind}.img"
    if kind == "fat32":
        subprocess.run(["truncate", "-s", "34M", str(image)], check=True)
        subprocess.run(["mkfs.fat", "-F", "32", "-s", "1", str(image)], check=True, capture_output=True)
    else:
        subprocess.run(["truncate", "-s", "8M", str(image)], check=True)
        subprocess.run(["mkfs.exfat", str(image)], check=True, capture_output=True)
    subprocess.run([str(program), "populate", str(image)], check=True)
    return image


def sweep(program, work, kind, leaks):
    """Returns the failures (cut, reason); an empty list means every cut recovered."""
    image = make_image(work, kind, program)
    writes = int(subprocess.run([str(program), "count", str(image)], capture_output=True, text=True,
                                check=True).stdout)
    cut, after = work / "cut.img", work / "after.img"
    failures, notes = [], {}
    for n in range(writes + 1):
        subprocess.run([str(program), "cut", str(image), str(cut), str(n)], check=True)
        result = subprocess.run([str(program), "boot", str(cut), str(after)], capture_output=True, text=True)
        if result.returncode != 0:
            failures.append((n, result.stderr.strip()))
            continue
        problems = MIGRATION.fsck_problems(kind, after)
        if problems:
            failures.append((n, "fsck: " + "; ".join(problems)))
            continue
        for note in MIGRATION.fsck_notes(kind, after, leaks):
            notes[note] = notes.get(note, 0) + 1
    return writes, failures, notes


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    MIGRATION.check_tools()
    with tempfile.TemporaryDirectory(prefix="orbitink-safe-write-") as tmp:
        work = Path(tmp)
        source = Path(sys.argv[1]).resolve()
        program = MIGRATION.build(work / "real", source, SOURCES, INCLUDES, "safewrite")
        leaks = {}
        for kind in ("fat32", "exfat"):
            writes, failures, notes = sweep(program, work, kind, leaks)
            assert not failures, f"{kind}: {len(failures)} of {writes + 1} cuts not recovered, first: {failures[0]}"
            tolerated = ", ".join(f"{name} {count}" for name, count in sorted(notes.items())) or "none"
            print(f"PASS {kind}: {writes + 1} save cuts recovered with no shared data; "
                  f"tolerated fsck findings: {tolerated}", flush=True)
        for kind, (clusters, size) in sorted(leaks.items()):
            print(f"{kind}: largest leak after a recovered cut = {clusters} cluster(s) ({size} bytes)", flush=True)

        mutants = (("plain remove()", ["-DSAFE_WRITE_PLAIN_REMOVE=1"], None, ("fat32", "exfat")),
                   ("truncate without patch 0010", [], "0010-fatfile-truncate-entry-first.patch", ("fat32",)))
        for name, flags, without, kinds in mutants:
            folder = work / ("mutant-" + str(len(flags)) + str(bool(without)))
            mutant = MIGRATION.build(folder, source, SOURCES, INCLUDES, "safewrite", flags, without)
            for kind in kinds:
                writes, failures, _ = sweep(mutant, work, kind, {})
                assert failures, f"mutant {name} on {kind}: every cut recovered, the test misses the defect"
                print(f"PASS mutant {name} on {kind}: caught ({len(failures)} of {writes + 1} cuts fail, "
                      f"first after {failures[0][0]} writes: {failures[0][1]})", flush=True)


if __name__ == "__main__":
    main()
