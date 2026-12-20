#!/usr/bin/env python3
"""Checks scripts/firmware_resource_report.py on a small hand-built Xtensa ELF.

The ELF holds a flash code section with two functions (`entry a1, 32` and
`entry a1, 1048`), a function that does not start with `entry`, and a zeroed
DRAM section, so each reported number is known in advance.
"""

import json
import os
import pathlib
import struct
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))

import firmware_resource_report as frr  # noqa: E402


def entry(frame_bytes: int) -> bytes:
    imm = frame_bytes // 8
    return bytes([0x36, 0x01 | ((imm & 0x0F) << 4), imm >> 4])


def build_elf(path: str) -> None:
    text = entry(32) + entry(1048) + b"\x00\x00\x00"
    shstr = b"\0.flash.text\0.dram0.bss\0.symtab\0.strtab\0.shstrtab\0"
    strtab = b"\0small\0big\0notentry\0"
    base = 0x42000020
    syms = [
        struct.pack("<IIIBBH", 0, 0, 0, 0, 0, 0),
        struct.pack("<IIIBBH", 1, base + 0, 3, 0x12, 0, 1),
        struct.pack("<IIIBBH", 7, base + 3, 3, 0x12, 0, 1),
        struct.pack("<IIIBBH", 11, base + 6, 3, 0x12, 0, 1),
    ]
    symtab = b"".join(syms)

    blobs = []
    offset = 52

    def add(blob):
        nonlocal offset
        start = offset
        blobs.append(blob)
        offset += len(blob)
        return start

    text_off = add(text)
    sym_off = add(symtab)
    str_off = add(strtab)
    shstr_off = add(shstr)
    shoff = offset

    def name(n):
        return shstr.index(n.encode() + b"\0")

    sections = [
        (0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
        (name(".flash.text"), 1, 0x6, base, text_off, len(text), 0, 0, 4, 0),
        (name(".dram0.bss"), 8, 0x3, 0x3FC80000, 0, 100, 0, 0, 4, 0),
        (name(".symtab"), 2, 0, 0, sym_off, len(symtab), 4, 1, 4, 16),
        (name(".strtab"), 3, 0, 0, str_off, len(strtab), 0, 0, 1, 0),
        (name(".shstrtab"), 3, 0, 0, shstr_off, len(shstr), 0, 0, 1, 0),
    ]
    header = b"\x7fELF\x01\x01\x01" + b"\0" * 9
    header += struct.pack("<HHIIIIIHHHHHH", 2, 94, 1, base, 0, shoff, 0, 52, 0, 0, 40, len(sections), 5)
    with open(path, "wb") as handle:
        handle.write(header)
        for blob in blobs:
            handle.write(blob)
        for sec in sections:
            handle.write(struct.pack("<IIIIIIIIII", *sec))


class FirmwareResourceReportTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.elf = os.path.join(self.tmp.name, "fw.elf")
        build_elf(self.elf)

    def tearDown(self):
        self.tmp.cleanup()

    def test_regions_and_frames(self):
        m = frr.measure(self.elf, [], None)
        self.assertEqual(m["regions"]["flash_text"], 9)
        self.assertEqual(m["regions"]["dram_bss"], 100)
        self.assertEqual(m["frames"], {"small": 32, "big": 1048})

    def test_compare_shows_deltas(self):
        before = os.path.join(self.tmp.name, "before.json")
        self.assertEqual(frr.main([self.elf, "--json", before]), 0)
        with open(before, encoding="utf-8") as handle:
            data = json.load(handle)
        data["frames"]["big"] = 1000
        data["regions"]["dram_bss"] = 120
        with open(before, "w", encoding="utf-8") as handle:
            json.dump(data, handle)
        text = frr.render(frr.measure(self.elf, [], None), data, 5)
        self.assertIn("| dram_bss | 100 (-20) |", text)
        self.assertIn("| 1048 (+48) | `big` |", text)

    def test_riscv_prologues(self):
        # Bytes copied from the Metalio (ESP32-S31) build.
        large = bytes.fromhex("fd72feb8938202f4856716919387070e")  # c.lui t0; cm.push; addi t0; c.lui; c.add sp, t0
        self.assertEqual(frr.riscv_frame(large), 4400)
        self.assertEqual(frr.riscv_frame(bytes.fromhex("4ab8")), 48)  # cm.push {ra}, -48 (16 + 2 x 16)
        self.assertEqual(frr.riscv_frame((0xFE010113).to_bytes(4, "little")), 32)  # addi sp, sp, -32
        self.assertEqual(frr.riscv_frame((0x7139).to_bytes(2, "little")), 64)  # c.addi16sp sp, -64
        self.assertIsNone(frr.riscv_frame(bytes.fromhex("05458280")))  # c.li a0, 1; ret: no frame

    def test_rejects_a_non_elf_file(self):
        bad = os.path.join(self.tmp.name, "bad.elf")
        with open(bad, "wb") as handle:
            handle.write(b"not an elf")
        with self.assertRaises(ValueError):
            frr.Elf32(bad)


if __name__ == "__main__":
    unittest.main()
