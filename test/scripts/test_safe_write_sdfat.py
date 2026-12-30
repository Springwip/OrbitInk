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

PERF-1: HalStorage::removeDir (sdfat_safe::removeTree) is measured in sector reads against
the per-path loops (SdFat remove() before SDF-2, removeFile in 8f3b743) for 50, 300 and 1,000
files, with a bound; and run on folders holding the two entries of a cut rename (a mutant
without its shared-chain sweep must fail).

Full card: a write on a full FAT32 or exFAT card must be refused, not run forever, and writes
must work again once a file is removed (a mutant without SdFat patch 0011 must hang on exFAT).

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


def full_card(program, work, kind):
    """Fills a card; True when the writes on it returned, False when one never did."""
    image = make_image(work, kind, program)
    try:
        result = subprocess.run([str(program), "fullcard", str(image)], capture_output=True, text=True, timeout=20)
    except subprocess.TimeoutExpired:
        return False
    assert result.returncode == 0, f"{kind}: full card: {result.stderr}"
    assert MIGRATION.fsck_problems(kind, image) == [], MIGRATION.fsck_problems(kind, image)
    return True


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

        for kind in ("fat32", "exfat"):
            assert full_card(program, work, kind), f"{kind}: a write on a full card never returned"
            print(f"PASS {kind}: a full card refuses a write, then takes one once a file is removed", flush=True)
        endless = MIGRATION.build(work / "mutant-full-card", source, SOURCES, INCLUDES, "safewrite",
                                  without="0011-exfatpartition-end-search-on-a-full-card.patch")
        assert not full_card(endless, work, "exfat"), "without patch 0011 the full card test misses the defect"
        print("PASS mutant without patch 0011 on exfat: caught (the write never returned)", flush=True)

        # RO-1: a file with the FAT read-only attribute is refused, as SdFat remove() does.
        for kind in ("fat32", "exfat"):
            image = make_image(work, kind, program)
            subprocess.run([str(program), "readonly", str(image)], check=True)
            assert MIGRATION.fsck_problems(kind, image) == [], MIGRATION.fsck_problems(kind, image)
            print(f"PASS {kind}: read-only files are refused by removeFile and removeTree", flush=True)

        # PERF-1: removing a folder costs folder reads in proportion to its size (removeTree:
        # one sweep for shared chains, files removed through the listing's handle), not to its
        # size squared like removing each path (8f3b743, and SdFat remove() before it).
        for files in (50, 300, 1000):
            reads = {}
            for way in ("plain", "perfile", "tree"):
                image = work / "bench.img"
                subprocess.run(["truncate", "-s", "0", str(image)], check=True)
                subprocess.run(["truncate", "-s", "34M", str(image)], check=True)
                subprocess.run(["mkfs.fat", "-F", "32", "-s", "1", str(image)], check=True, capture_output=True)
                result = subprocess.run([str(program), "removedir", str(image), str(files), way],
                                        capture_output=True, text=True, check=True)
                reads[way] = int(result.stdout.split()[0])
                if way == "tree":
                    assert MIGRATION.fsck_problems("fat32", image) == [], MIGRATION.fsck_problems("fat32", image)
            assert reads["tree"] <= reads["plain"], reads
            assert reads["tree"] <= 10 * files + 200, f"{files} files: {reads['tree']} sector reads"
            print(f"PASS removeDir of {files} files (+{files // 10} in a subfolder): sector reads "
                  f"SdFat remove {reads['plain']}, per-file safe remove {reads['perfile']}, "
                  f"removeTree {reads['tree']}", flush=True)

        # removeTree on a folder holding the two entries a cut rename leaves on one chain:
        # the chain is freed once, the removal succeeds, then a large file is written. The
        # mutant without the shared-chain sweep must fail.
        mutant_header = work / "mutant-tree"
        mutant_header.mkdir()
        header = (ROOT / "lib/StorageMigration/SdFatSafeRemove.h").read_text()
        sweep_line = "if (clusters[i] == clusters[i - 1]) clusters[shared++] = clusters[i];"
        assert header.count(sweep_line) == 1, "SdFatSafeRemove.h changed: update the removeTree mutant"
        (mutant_header / "SdFatSafeRemove.h").write_text(header.replace(sweep_line, "(void)0;"))
        tree_mutant = MIGRATION.build(work / "mutant-tree-build", source, SOURCES, [mutant_header] + INCLUDES,
                                      "safewrite")
        for kind in ("fat32", "exfat"):
            base, cut, after = work / "rename.img", work / "rename-cut.img", work / "rename-after.img"
            found = 0
            for n in range(200):
                if kind == "fat32":
                    subprocess.run(["truncate", "-s", "0", str(base)], check=True)
                    subprocess.run(["truncate", "-s", "34M", str(base)], check=True)
                    subprocess.run(["mkfs.fat", "-F", "32", "-s", "1", str(base)], check=True, capture_output=True)
                else:
                    subprocess.run(["truncate", "-s", "0", str(base)], check=True)
                    subprocess.run(["truncate", "-s", "8M", str(base)], check=True)
                    subprocess.run(["mkfs.exfat", str(base)], check=True, capture_output=True)
                subprocess.run([str(program), "renamecut", str(base), str(cut), str(n)], check=True)
                if subprocess.run([str(program), "shared", str(cut)]).returncode != 0:
                    continue
                found += 1
                result = subprocess.run([str(program), "removetree", str(cut), str(after)], capture_output=True,
                                        text=True)
                assert result.returncode == 0, f"{kind}: removeTree on a cut rename (cut {n}): {result.stderr}"
                problems = MIGRATION.fsck_problems(kind, after)
                assert problems == [], f"{kind}: removeTree on a cut rename (cut {n}): fsck {problems}"
                caught = subprocess.run([str(tree_mutant), "removetree", str(cut), str(after)],
                                        capture_output=True, text=True).returncode != 0 or \
                    MIGRATION.fsck_problems(kind, after) != []
                assert caught, f"{kind}: removeTree without the shared-chain sweep passed (cut {n})"
            assert found, f"{kind}: no cut left the two entries of a rename"
            print(f"PASS {kind}: removeTree on {found} cut-rename state(s) frees the shared chain once "
                  f"(mutant without the sweep caught)", flush=True)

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
