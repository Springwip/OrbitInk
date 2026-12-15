#!/usr/bin/env python3
"""Directory reading before and after the OrbitInk SdFat patches 0005 and 0009 (SDF-1).

0005 changes how FatFile::open() follows long-name entries, 0009 how exFAT openNext()
lists entry sets. Both are in every firmware build, so this proves they change nothing on
normal folders and show exactly the intended difference on damaged ones:
  - a corpus written by the published SdFat (long names of 1 to 20 fragments, 8.3 names,
    lower-case short names, dot names, 1,100 entries with 0xE5 holes in the
    middle) is listed and every entry opened by path, with the published SdFat 2.3.1 and
    with the patched copy, on FAT32 and exFAT: the outputs must be identical;
  - a series of 20 long names sharing their first characters is part of the corpus;
  - raw-edited FAT32 folders (an orphaned long-name part before the same name, before
    another name, a 0xE5 in the middle of a sequence, a wrong checksum) must differ only
    where 0005 finds a name the published SdFat could not.

ALIAS-1: with millis() frozen, 20 volumes of a series moved into one folder must all succeed
on the patched SdFat (the published one gives up, which the test also checks).

Usage: python3 test/scripts/test_sdfat_lookup_corpus.py /path/to/unpatched/SdFat-2.3.1
"""

import importlib.util
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
CRAFT = "/craft/craft file {:02d} with a name of three fragments.epub"


def build(work, source, patched, frozen=False):
    tag = ("patched" if patched else "published") + ("-frozen" if frozen else "")
    project = work / tag
    dependency = project / ".pio/libdeps/test/SdFat"
    shutil.copytree(source, dependency)
    if patched:
        shutil.copytree(ROOT / "scripts/sdfat_patches", project / "scripts/sdfat_patches")
        spec = importlib.util.spec_from_file_location("patch_sdfat", ROOT / "scripts/patch_sdfat.py")
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        module.apply_patches(project, dependency)
    stubs = work / ("stubs-frozen" if frozen else "stubs")
    if not stubs.exists():
        (stubs / "SdCard").mkdir(parents=True)
        (stubs / "SdCard/SdCard.h").write_text(
            "#include <common/SysCall.h>\n#include <common/FsBlockDeviceInterface.h>\n")
        (stubs / "HostPrelude.h").write_text(
            "#pragma once\n#include <algorithm>\n#include <chrono>\n#include <cstring>\n"
            "class __FlashStringHelper;\n" + (
                # ALIAS-1: every alias built within one millisecond (a fast batch at worst).
                "inline unsigned long millis() { return 1000; }\n" if frozen else
                # SdFat builds the ~HHHH short alias of a long name from millis() and gives up
                # after 98 tries within one millisecond: a counter keeps the corpus writable at
                # host speed and makes the images identical from one run to the next.
                "inline unsigned long millis() {\n  static unsigned long ticks = 0;\n  return ++ticks;\n}\n"))
    src = dependency / "src"
    sources = [ROOT / "test/sdfat_corpus/CorpusProbe.cpp"]
    for folder in ("common", "FatLib", "ExFatLib", "FsLib"):
        sources += sorted((src / folder).glob("*.cpp"))
    program = work / f"probe-{tag}"
    subprocess.run(["c++", "-std=c++17", "-O1", "-w", "-include", str(stubs / "HostPrelude.h"),
                    "-DENABLE_ARDUINO_FEATURES=0", "-DENABLE_ARDUINO_SERIAL=0", "-DENABLE_ARDUINO_STRING=0",
                    "-DUSE_BLOCK_DEVICE_INTERFACE=1", "-DUSE_SEPARATE_FAT_CACHE=1", "-I" + str(stubs),
                    "-I" + str(src), *map(str, sources), "-o", str(program)], check=True)
    return program


def probe(program, image, names):
    result = subprocess.run([str(program), "probe", str(image), str(names)], capture_output=True, text=True,
                            check=True)
    return result.stdout.splitlines()


class Fat32:
    """Just enough FAT32 to find a folder's entries and edit them in place."""

    def __init__(self, path):
        self.path = path
        self.data = bytearray(path.read_bytes())
        self.bps, self.spc, reserved, fats = struct.unpack_from("<HBHB", self.data, 11)
        fat_size = struct.unpack_from("<I", self.data, 36)[0]
        self.root = struct.unpack_from("<I", self.data, 44)[0]
        self.fat = reserved * self.bps
        self.first_data = (reserved + fats * fat_size) * self.bps

    def chain(self, cluster):
        while 2 <= cluster < 0x0FFFFFF8:
            yield cluster
            cluster = struct.unpack_from("<I", self.data, self.fat + cluster * 4)[0] & 0x0FFFFFFF

    def entries(self, cluster):
        size = self.bps * self.spc
        return [self.first_data + (c - 2) * size + i for c in self.chain(cluster) for i in range(0, size, 32)]

    def find_folder(self, short):
        for offset in self.entries(self.root):
            if self.data[offset:offset + 11] == short.ljust(11).encode() and self.data[offset + 11] & 0x10:
                return struct.unpack_from("<H", self.data, offset + 20)[0] << 16 | \
                    struct.unpack_from("<H", self.data, offset + 26)[0]
        raise AssertionError(f"folder {short} not found")

    def sets(self, cluster):
        """Each long-name set as ([fragment offsets], short entry offset), in folder order."""
        pending, out = [], []
        for offset in self.entries(cluster):
            first, attributes = self.data[offset], self.data[offset + 11]
            if first == 0:
                break
            if first == 0xE5 or first == 0x2E:  # deleted, or the folder's "." and ".."
                pending = []
            elif attributes == 0x0F:
                pending.append(offset)
            else:
                out.append((pending, offset))
                pending = []
        return out

    def save(self):
        self.path.write_bytes(bytes(self.data))


def craft_damage(image):
    """Four damaged sets in /craft. Returns the names whose lookup 0005 may change."""
    fat = Fat32(image)
    sets = fat.sets(fat.find_folder("CRAFT"))
    assert len(sets) == 12 and all(len(fragments) == 4 for fragments, _ in sets), sets
    d = fat.data
    # A cut remove() marks the short entry deleted before the long-name parts; the next
    # create of the same name reuses the freed slots from the short entry on, so the
    # orphaned parts sit right before the new set. Set 5's slots become a deleted entry
    # followed by a copy of set 6's long name, directly before set 6: the case that hid
    # /.orbitink.
    slots5 = sets[5][0] + [sets[5][1]]
    for target, source in zip(slots5[1:], sets[6][0]):
        d[target:target + 32] = d[source:source + 32]
    d[slots5[0]] = 0xE5
    # Set 2 becomes an orphaned long name of ANOTHER name (its own, moved one slot down)
    # right before set 3: set 3 must stay findable, set 2 not listed.
    slots2 = sets[2][0] + [sets[2][1]]
    for k in range(len(slots2) - 1, 0, -1):
        d[slots2[k]:slots2[k] + 32] = d[slots2[k - 1]:slots2[k - 1] + 32]
    d[slots2[0]] = 0xE5
    # Set 8: a 0xE5 in the middle of its long-name sequence: its long name is broken.
    d[sets[8][0][1]] = 0xE5
    # Set 9: the long name's checksum no longer matches its short entry.
    for offset in sets[9][0]:
        d[offset + 13] ^= 0x5A
    fat.save()
    return {CRAFT.format(6)}


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with tempfile.TemporaryDirectory(prefix="orbitink-corpus-") as tmp:
        work = Path(tmp)
        source = Path(sys.argv[1]).resolve()
        published = build(work, source, patched=False)
        patched = build(work, source, patched=True)
        names = work / "names.txt"
        names.write_text("\n".join([CRAFT.format(i) for i in range(12)] + [
            "/mixed/readme.txt", "/mixed/README2.TXT", "/mixed/book one.epub", "/mixed/BOOKON~1.EPU",
            "/big/F0000000.BIN", "/big/F0000007.BIN", "/big/A rather long book title number 0007 - Author Name.epub",
            "/big/a rather long book title number 0008 - author name.EPUB", "/missing", "/craft/CRAFTF~1.EPU",
        ]) + "\n")

        for kind in ("fat32", "exfat"):
            image = work / f"{kind}.img"
            if kind == "fat32":
                subprocess.run(["truncate", "-s", "34M", str(image)], check=True)
                subprocess.run(["mkfs.fat", "-F", "32", "-s", "1", str(image)], check=True, capture_output=True)
            else:
                subprocess.run(["truncate", "-s", "16M", str(image)], check=True)
                subprocess.run(["mkfs.exfat", str(image)], check=True, capture_output=True)
            subprocess.run([str(published), "populate", str(image)], check=True)
            before, after = probe(published, image, names), probe(patched, image, names)
            assert len(before) > 2000, len(before)
            assert before == after, f"{kind}: the patches change a normal folder:\n" + \
                "\n".join(sorted(set(before) ^ set(after))[:40])
            print(f"PASS {kind}: {len(before)} listing and lookup lines identical before and after the patches",
                  flush=True)

        damaged = work / "fat32.img"
        changed = craft_damage(damaged)
        before, after = probe(published, damaged, names), probe(patched, damaged, names)
        only_before, only_after = set(before) - set(after), set(after) - set(before)
        assert only_before == {f"open {name} missing" for name in changed}, only_before
        assert {line.split(" -> ")[0] for line in only_after} == {f"open {name}" for name in changed}, only_after
        listed = [line for line in after if line.startswith("list /craft/")]
        found = [line for line in after if line.startswith(f"open {CRAFT.format(6)} -> ")]
        assert found and any(line.split(" size=")[1] in found[0] for line in listed if CRAFT.format(6) in line), \
            (found, listed)
        print("PASS damaged FAT32 folder: the only difference is the name after an orphaned long-name part, "
              "now found and opened as the same entry the listing shows", flush=True)
        for line in sorted(only_before | only_after):
            print("  " + line)

        # ALIAS-1: 20 volumes of a series moved into one folder within one millisecond.
        # The published SdFat proposes the same ~HHHH on every try and gives up; patch 0005
        # varies it per try. FAT32 only: exFAT has no short names.
        frozen = {patched_build: build(work, source, patched=patched_build, frozen=True)
                  for patched_build in (False, True)}
        for patched_build, program in frozen.items():
            image = work / "series.img"
            subprocess.run(["truncate", "-s", "34M", str(image)], check=True)
            subprocess.run(["mkfs.fat", "-F", "32", "-s", "1", str(image)], check=True, capture_output=True)
            result = subprocess.run([str(program), "series", str(image)], capture_output=True, text=True)
            summary = result.stdout.strip().splitlines()[-1] if result.stdout.strip() else result.stderr
            if patched_build:
                assert result.returncode == 0, f"patched SdFat, series moved in one millisecond: {result.stdout}"
                print(f"PASS ALIAS-1 patched: {summary} with millis() frozen", flush=True)
            else:
                assert result.returncode == 1, f"published SdFat was expected to fail the frozen batch: {result.stdout}"
                print(f"PASS ALIAS-1 published (reference): {summary} with millis() frozen, as expected", flush=True)


if __name__ == "__main__":
    main()
