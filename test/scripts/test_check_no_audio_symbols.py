#!/usr/bin/env python3
"""Tests for scripts/check_no_audio_symbols.py on small hand-built ELF files."""

import os
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SCRIPT = os.path.join(ROOT, "scripts", "check_no_audio_symbols.py")
sys.path.insert(0, os.path.join(ROOT, "scripts"))

import check_no_audio_symbols  # noqa: E402


def elf32(symbols):
    """A minimal ELF32 with a .symtab and its .strtab holding `symbols`."""
    strtab = b"\0" + b"".join(name.encode() + b"\0" for name in symbols)
    entries = [struct.pack("<IIIBBH", 0, 0, 0, 0, 0, 0)]
    offset = 1
    for name in symbols:
        entries.append(struct.pack("<IIIBBH", offset, 0, 0, 0x12, 0, 1))
        offset += len(name) + 1
    symtab = b"".join(entries)
    header_size = 52
    symtab_offset = header_size
    strtab_offset = symtab_offset + len(symtab)
    shoff = strtab_offset + len(strtab)
    shoff += (-shoff) % 4
    header = b"\x7fELF" + bytes([1, 1, 1]) + bytes(9)
    header += struct.pack("<HHIIIIIHHHHHH", 2, 94, 1, 0, 0, shoff, 0, header_size, 0, 0, 40, 3, 0)
    body = header + symtab + strtab
    body += b"\0" * (shoff - len(body))
    null_section = struct.pack("<IIIIIIIIII", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)
    symtab_section = struct.pack("<IIIIIIIIII", 0, 2, 0, 0, symtab_offset, len(symtab), 2, 1, 4, 16)
    strtab_section = struct.pack("<IIIIIIIIII", 0, 3, 0, 0, strtab_offset, len(strtab), 0, 0, 1, 0)
    return body + null_section + symtab_section + strtab_section


class CheckNoAudioSymbolsTest(unittest.TestCase):
    def run_on(self, symbols):
        with tempfile.NamedTemporaryFile(suffix=".elf", delete=False) as handle:
            handle.write(elf32(symbols))
            path = handle.name
        try:
            return subprocess.run([sys.executable, SCRIPT, path], capture_output=True, text=True)
        finally:
            os.unlink(path)

    def test_reads_every_symbol(self):
        names = check_no_audio_symbols.elf_symbols(elf32(["setup", "loop", "_ZN9GfxRenderer4drawEv"]))
        self.assertIn("setup", names)
        self.assertIn("_ZN9GfxRenderer4drawEv", names)

    def test_firmware_without_audio_passes(self):
        result = self.run_on(["setup", "loop", "_ZN10Dictionary6locateEv"])
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_each_audio_library_fails(self):
        for symbol in ["mp3dec_decode_frame", "NeAACDecOpen", "sonicCreateStream", "_ZN9Audiobook4openEv",
                       "_ZN15MetalioBtModule7setModeEi"]:
            with self.subTest(symbol=symbol):
                result = self.run_on(["setup", symbol])
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn(symbol, result.stdout)

    def test_rejects_a_file_that_is_not_elf(self):
        with self.assertRaises(ValueError):
            check_no_audio_symbols.elf_symbols(b"not an elf")


if __name__ == "__main__":
    unittest.main()
