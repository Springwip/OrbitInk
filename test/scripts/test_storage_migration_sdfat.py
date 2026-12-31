#!/usr/bin/env python3
"""Cut the /.orbitink/ migration after every sector write, on the real SdFat, FAT32 and exFAT.

beta.3 n° 1, lot B (plan § 10, "lot B renforcé"). The patched SdFat 2.3.1 is built for the
host with lib/StorageMigration and test/storage_migration_sdfat/SdFatCutTest.cpp, over an
image formatted by mkfs.fat / mkfs.exfat and filled by SdFat itself. For every N from 0 to
the number of sector writes of an uninterrupted run:
  - the run stops after N sector writes (power cut);
  - the next boot runs to the end: the listing (paths, sizes, content hashes) must equal
    the uninterrupted run's, and fsck -n must find the volume clean, except for clusters a
    cut leaked (no data lost; a card check on a computer reclaims them, plan § 10 state 3).
    The largest leak is printed (FSCK-1): restart the reader before checking the card on a
    computer, so the migration finishes first; the check then has at most that to reclaim.
The same is done for revert (rollback to an older firmware), recovered either by retrying the
revert or by booting the current firmware again.

Usage: python3 test/scripts/test_storage_migration_sdfat.py /path/to/unpatched/SdFat-2.3.1
Needs c++, mkfs.fat, fsck.fat (dosfstools) and mkfs.exfat, fsck.exfat (exfatprogs).
"""

import importlib.util
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import exfat_accounting  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
LAYOUTS = ("crosspoint", "crossink", "conflicts", "emptytarget", "foreignjournal")
# emptytarget: the zero-length target the migration replaced does not come back on revert.
REVERT_CHANGES = {"emptytarget": {"/.crosspoint/server.txt 0 811c9dc5"}}
FSCK = {"fat32": ["fsck.fat", "-n"], "exfat": ["fsck.exfat", "-n"]}
# fsck.fat lines that only describe what any cut SdFat write can leave and no reader minds:
# clusters allocated in the FAT but used by no entry, a second FAT copy one write behind the
# first (SdFat writes FAT 1, then its mirror; readers use FAT 1), and long-name parts left
# without their short entry (remove() deletes the short entry first), including such a part
# right before a new name (SdFat patch 0005 makes the lookup restart there, as other FAT
# drivers do; the listing check above proves the name is found). No data is lost and
# a card check on a computer tidies both. Anything else (cross-linked or dangling chains,
# bad entries) fails.
LEAK_ONLY = re.compile(r"^(Free cluster summary wrong|Reclaimed \d+ unused clusters|"
                       r"Orphaned long file name part \".*\"|\s*Auto-deleting\.|"
                       r"FATs differ but appear to be intact\.|\s*Using first FAT\.|"
                       r"A new long file name starts within an old one\.|\s*Not auto-correcting this\.|"
                       r"Leaving filesystem unchanged\.|.*: \d+ files, \d+/\d+ clusters|"
                       r"fsck\.fat \S+ \(\d{4}-\d\d-\d\d\)|Checking we can access the last sector of the filesystem|"
                       r"\s*\d+ vs\. \d+|\s*Auto-correcting\.|\s*Free cluster summary .*|"
                       r"Reclaimed \d+ unused cluster(s)? \(\d+ bytes\)\.?)$")


def load_patcher():
    spec = importlib.util.spec_from_file_location("patch_sdfat", ROOT / "scripts/patch_sdfat.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def build(work, source, sources=None, includes=(), name="cuttest", flags=(), without=None):
    """The patched SdFat with the cut test (or `sources`), built for the host. `includes` come
    first (a mutant header can stand in for a real one). `without`: an SdFat patch taken back
    out after the others (mutant builds of test_safe_write_sdfat.py)."""
    work.mkdir(parents=True, exist_ok=True)
    project = work / "project"
    shutil.copytree(ROOT / "scripts/sdfat_patches", project / "scripts/sdfat_patches")
    dependency = project / ".pio/libdeps/test/SdFat"
    shutil.copytree(source, dependency)
    load_patcher().apply_patches(project, dependency)
    if without:
        subprocess.run(["git", "apply", "--reverse", str(project / "scripts/sdfat_patches" / without)],
                       cwd=dependency, check=True)
    stubs = work / "stubs"
    (stubs / "SdCard").mkdir(parents=True)
    (stubs / "SdCard/SdCard.h").write_text(
        "#include <common/SysCall.h>\n#include <common/FsBlockDeviceInterface.h>\n")
    (stubs / "HostPrelude.h").write_text(
        "#pragma once\n#include <algorithm>\n#include <chrono>\n#include <cstring>\n"
        "class __FlashStringHelper;\n"
        "inline unsigned long millis() {\n"
        "  return static_cast<unsigned long>(std::chrono::duration_cast<std::chrono::milliseconds>(\n"
        "      std::chrono::steady_clock::now().time_since_epoch()).count());\n}\n")
    src = dependency / "src"
    sources = list(sources or [ROOT / "test/storage_migration_sdfat/SdFatCutTest.cpp",
                               ROOT / "lib/StorageMigration/StorageMigration.cpp"])
    for folder in ("common", "FatLib", "ExFatLib", "FsLib"):
        sources += sorted((src / folder).glob("*.cpp"))
    program = work / name
    # The device build sets USE_SEPARATE_FAT_CACHE=1 (platformio.ini).
    subprocess.run(["c++", "-std=c++17", "-O1", "-include", str(stubs / "HostPrelude.h"),
                    "-DENABLE_ARDUINO_FEATURES=0", "-DENABLE_ARDUINO_SERIAL=0", "-DENABLE_ARDUINO_STRING=0",
                    "-DUSE_BLOCK_DEVICE_INTERFACE=1", "-DUSE_SEPARATE_FAT_CACHE=1", "-I" + str(stubs),
                    "-I" + str(src), *("-I" + str(folder) for folder in includes),
                    "-I" + str(ROOT / "lib/StorageMigration"), "-I" + str(ROOT / "lib/StoragePaths"), *flags,
                    *map(str, sources), "-o", str(program)], check=True)
    return program


def make_image(work, kind, layout, program):
    image = work / f"{kind}-{layout}.img"
    if kind == "fat32":
        # FAT32 needs 65525 clusters at least: 512-byte clusters on 34 MiB.
        subprocess.run(["truncate", "-s", "34M", str(image)], check=True)
        subprocess.run(["mkfs.fat", "-F", "32", "-s", "1", str(image)], check=True, capture_output=True)
    else:
        subprocess.run(["truncate", "-s", "8M", str(image)], check=True)
        subprocess.run(["mkfs.exfat", str(image)], check=True, capture_output=True)
    subprocess.run([str(program), "populate", str(image), layout], check=True)
    return image


# fsck.exfat findings of the same nature: an entry set cut while SdFat wrote or removed it
# across two directory sectors (file and stream entries without their name, so a wrong set
# checksum and a stray secondary entry). SdFat patch 0009 no longer lists such a fragment;
# the listing check proves every real file is intact. Only these lines and their summary pass.
KNOWN_DOSFSTOOLS = ("4.2",)
# fsck -n exit status when it found problems and left them: anything else fails at once.
FINDINGS_EXIT = {"fat32": 1, "exfat": 4}
KNOWN_EXFATPROGS = ("1.2.2", "1.3.2")  # 1.2.2: Ubuntu 24.04 package; 1.3.2: CI runner
EXFAT_FRAGMENT_ONLY = re.compile(r"^(exfatprogs version : .*|"
                                 # exfatprogs 1.2.2 / 1.3.2 (CI runner) wordings of the same findings
                                 r"ERROR: .*: the checksum (\d+ )?of a file is wrong(, expected: 0x[0-9a-f]+)? "
                                 r"at 0x[0-9a-f]+\. Delete \(y/N\)\? n|"
                                 r"ERROR: .*: unknown entry type 0xc[01] (at [0-9a-f]+ )?at 0x[0-9a-f]+\. Delete \(y/N\)\? n|"
                                 r".*: corrupted\. directories \d+, files \d+|"
                                 r".*: files corrupted \d+, files fixed 0)$")


def fsck_problems(kind, image):
    result = subprocess.run(FSCK[kind] + [str(image)], capture_output=True, text=True)
    if result.returncode == 0:
        return []
    lines = [line for line in (result.stdout + result.stderr).splitlines() if line.strip()]
    if result.returncode != FINDINGS_EXIT[kind]:  # usage, I/O or internal errors: never tolerated
        return lines + [f"exit {result.returncode}"]
    if kind == "fat32":
        return [line for line in lines if not LEAK_ONLY.match(line)]
    if all(EXFAT_FRAGMENT_ONLY.match(line) for line in lines) and any("ERROR" in line for line in lines):
        return []
    return lines or [f"exit {result.returncode}"]


NOTE_KINDS = (("Reclaimed", "cuts leaking a cluster"), ("Orphaned long file name", "orphaned long-name parts"),
              ("starts within an old one", "orphaned long-name part before a name"),
              ("FATs differ", "FAT mirror behind"), ("of a file is wrong", "exFAT set fragment"))


LEAK_SIZE = re.compile(r"Reclaimed (\d+) unused clusters? \((\d+) bytes\)")


def fsck_notes(kind, image, leaks, exfat_leak_limit=None):
    """The tolerated findings fsck reported, by kind (Free cluster summary is SdFat's norm).
    The largest leak seen (clusters, bytes) is kept in leaks[kind]: FSCK-1, published in the
    migration plan."""
    result = subprocess.run(FSCK[kind] + [str(image)], capture_output=True, text=True)
    text = result.stdout + result.stderr
    for clusters, size in LEAK_SIZE.findall(text):
        leaks[kind] = max(leaks.get(kind, (0, 0)), (int(clusters), int(size)))
    if kind == "exfat":
        # fsck.exfat does not count leaks: account the clusters ourselves (FSCK-ex). A cluster
        # used by a live entry must never be free in the bitmap; a migration cut leaks at most
        # one (callers pass the bound: a safe-write cut can leak a whole file's clusters).
        counted = exfat_accounting.account(image)
        assert counted.used_but_free == 0, f"{image.name}: {counted.used_but_free} used cluster(s) free in the bitmap"
        if exfat_leak_limit is not None:
            assert counted.leak <= exfat_leak_limit, f"{image.name}: a cut leaked {counted.leak} clusters"
        leaks[kind] = max(leaks.get(kind, (0, 0)), (counted.leak, counted.leak * counted.cluster_bytes))
        # XLINK-ex (n° 38): a set cut before its name entries held the clusters of the file
        # being renamed (20 clusters counted twice before SdFat patch 0009 put such sets in
        # use only once their names are on the card).
        assert counted.crosslinked == 0, f"{image.name}: {counted.crosslinked} cluster(s) used by two entries"
    return {name for marker, name in NOTE_KINDS if marker in text}


def run(program, image, out, op):
    result = subprocess.run([str(program), "run", str(image), str(out), op], capture_output=True, text=True)
    assert result.returncode == 0, f"{op} on {image.name} failed: {result.stderr.strip()}"
    return result.stdout.splitlines()[1:]  # drop the outcome line: replayed runs report differently


def count(program, image, op):
    result = subprocess.run([str(program), "count", str(image), op], capture_output=True, text=True, check=True)
    return int(result.stdout)


def sweep(program, work, kind, layout, leaks):
    original_image = make_image(work, kind, layout, program)
    original = subprocess.run([str(program), "list", str(original_image)], capture_output=True, text=True,
                              check=True).stdout.splitlines()
    migrated_image = work / "migrated.img"
    migrated = run(program, original_image, migrated_image, "migrate")
    assert not any(line.startswith("/.crosspoint/") for line in migrated), migrated
    assert fsck_problems(kind, migrated_image) == [], fsck_problems(kind, migrated_image)
    writes = count(program, original_image, "migrate")
    cut, after = work / "cut.img", work / "after.img"
    notes = {}
    for n in range(writes + 1):
        subprocess.run([str(program), "cut", str(original_image), str(cut), "migrate", str(n)], check=True)
        listing = run(program, cut, after, "migrate")
        assert listing == migrated, f"{kind}/{layout}: cut after {n} of {writes} writes:\n" + \
            "\n".join(sorted(set(listing) ^ set(migrated)))
        problems = fsck_problems(kind, after)
        assert problems == [], f"{kind}/{layout}: cut after {n}: fsck: {problems}"
        for note in fsck_notes(kind, after, leaks, exfat_leak_limit=1):
            notes[note] = notes.get(note, 0) + 1

    # Rollback: a retried revert restores the old layout; a reboot of the current firmware
    # restores the migrated one.
    reverted_image = work / "reverted.img"
    reverted = run(program, migrated_image, reverted_image, "revert")
    journal = [line for line in reverted if "/migration." in line]
    # Journals are left out on both sides (foreignjournal: the foreign file was replaced by
    # the record, by design).
    original = [line for line in original
                if line not in REVERT_CHANGES.get(layout, set()) and "/migration." not in line]
    assert [line for line in reverted if line not in journal] == original, \
        "\n".join(sorted(set(reverted) ^ set(original)))
    revert_writes = count(program, migrated_image, "revert")
    for n in range(revert_writes + 1):
        subprocess.run([str(program), "cut", str(migrated_image), str(cut), "revert", str(n)], check=True)
        listing = run(program, cut, after, "revert")
        kept = [line for line in listing if "/migration." not in line]
        assert kept == original, f"{kind}/{layout}: revert cut after {n}, retried:\n" + \
            "\n".join(sorted(set(kept) ^ set(original)))
        assert fsck_problems(kind, after) == [], f"{kind}/{layout}: revert cut after {n}: {fsck_problems(kind, after)}"
        for note in fsck_notes(kind, after, leaks, exfat_leak_limit=1):
            notes[note] = notes.get(note, 0) + 1
        listing = run(program, cut, after, "migrate")
        assert listing == migrated, f"{kind}/{layout}: revert cut after {n}, current firmware booted again:\n" + \
            "\n".join(sorted(set(listing) ^ set(migrated)))
        assert fsck_problems(kind, after) == [], f"{kind}/{layout}: revert cut after {n}: {fsck_problems(kind, after)}"
        for note in fsck_notes(kind, after, leaks, exfat_leak_limit=1):
            notes[note] = notes.get(note, 0) + 1
    tolerated = ", ".join(f"{name} {count}" for name, count in sorted(notes.items())) or "none"
    print(f"PASS {kind}/{layout}: {writes + 1} migration cuts and {revert_writes + 1} revert cuts "
          f"recovered; tolerated fsck findings after recovery: {tolerated}", flush=True)


def loops(program, work, kind):
    """A folder moved into one of its own subfolders is refused, ordinary moves still work."""
    image = make_image(work, kind, "loops", program)
    result = subprocess.run([str(program), "loops", str(image)], capture_output=True, text=True)
    assert result.returncode == 0, f"{kind}: {result.stderr.strip()}"
    assert fsck_problems(kind, image) == [], fsck_problems(kind, image)
    print(f"PASS {kind}: a folder is never moved into itself", flush=True)


def check_tools():
    """The tools are there and fsck's version is one whose wordings were checked."""
    for tool in ("c++", "mkfs.fat", "fsck.fat", "mkfs.exfat", "fsck.exfat"):
        if not shutil.which(tool):
            sys.exit(f"missing tool: {tool}")
    # The tolerated findings are matched by fsck's text (only after a non-zero exit, and only
    # when EVERY line is recognised): only versions whose wordings were checked by hand are
    # accepted, so a new dosfstools or exfatprogs fails here instead of failing, or passing,
    # by accident. This is the version pin; CI installs what the runner image provides.
    with tempfile.TemporaryDirectory(prefix="orbitink-fsck-version-") as tmp:
        for kind, size, mkfs, pattern, known in (
                ("fat32", "34M", ["mkfs.fat", "-F", "32", "-s", "1"], r"fsck\.fat (\S+) \(", KNOWN_DOSFSTOOLS),
                ("exfat", "8M", ["mkfs.exfat"], r"exfatprogs version : (\S+)", KNOWN_EXFATPROGS)):
            probe = Path(tmp) / f"{kind}.img"
            subprocess.run(["truncate", "-s", size, str(probe)], check=True)
            subprocess.run(mkfs + [str(probe)], check=True, capture_output=True)
            result = subprocess.run(FSCK[kind] + [str(probe)], capture_output=True, text=True)
            found = re.search(pattern, result.stdout + result.stderr)
            if not found or found.group(1) not in known:
                sys.exit(f"unchecked {FSCK[kind][0]} version {found.group(1) if found else '?'}: check its "
                         f"wordings against the tolerated findings, then add the version to the known list")


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    check_tools()
    with tempfile.TemporaryDirectory(prefix="orbitink-migration-") as tmp:
        work = Path(tmp)
        program = build(work, Path(sys.argv[1]).resolve())
        leaks = {}
        for kind in ("fat32", "exfat"):
            loops(program, work, kind)
            for layout in LAYOUTS:
                sweep(program, work, kind, layout, leaks)
        for kind, (clusters, size) in sorted(leaks.items()):
            # Clusters are what a cut leaks (one per folder or file being moved at the cut);
            # bytes follow the cluster size: 512 B on the test image, usually 32 KB on a card.
            print(f"FSCK-1 {kind}: largest leak after a recovered cut = {clusters} cluster(s) "
                  f"({size} bytes on the test image)", flush=True)


if __name__ == "__main__":
    main()
