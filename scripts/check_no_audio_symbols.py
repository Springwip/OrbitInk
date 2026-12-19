#!/usr/bin/env python3
"""Fail when an EEGO A4 firmware ELF links any audio code.

OrbitInk may one day play audio on the Metalio E-Ink 4 Plus (study EchoPoint E9). Every
audio library must then stay out of the EEGO A4 firmware, which has no speaker and no
flash to spare. This check reads the ELF symbol table (no toolchain needed) and fails
on any symbol of the audio libraries OrbitInk could take in.

Usage: check_no_audio_symbols.py <firmware.elf>
"""

import re
import struct
import sys

# Symbol fragments of the audio code candidates: minimp3, FAAD2, Sonic, EchoPoint's
# Audiobook/AudioCore/MediaOverlay libraries and the Metalio Bluetooth audio module.
AUDIO_SYMBOL = re.compile(
    r"mp3dec_|NeAACDec|faad_|sonicCreateStream|sonicWrite|Audiobook|AudioCore|MediaOverlay|MetalioBtModule"
)


def elf_symbols(data):
    """Names of every symbol of a 32- or 64-bit little-endian ELF image."""
    if data[:4] != b"\x7fELF":
        raise ValueError("not an ELF file")
    is64 = data[4] == 2
    if data[5] != 1:
        raise ValueError("big-endian ELF is not supported")
    if is64:
        shoff, = struct.unpack_from("<Q", data, 0x28)
        shentsize, shnum = struct.unpack_from("<HH", data, 0x3A)
    else:
        shoff, = struct.unpack_from("<I", data, 0x20)
        shentsize, shnum = struct.unpack_from("<HH", data, 0x2E)
    sections = []
    for index in range(shnum):
        base = shoff + index * shentsize
        if is64:
            _, sh_type, _, _, offset, size, link, _, _, entsize = struct.unpack_from("<IIQQQQIIQQ", data, base)
        else:
            _, sh_type, _, _, offset, size, link, _, _, entsize = struct.unpack_from("<IIIIIIIIII", data, base)
        sections.append((sh_type, offset, size, link, entsize))
    names = []
    for sh_type, offset, size, link, entsize in sections:
        if sh_type not in (2, 11) or entsize == 0:  # SHT_SYMTAB, SHT_DYNSYM
            continue
        _, str_offset, str_size, _, _ = sections[link]
        strings = data[str_offset:str_offset + str_size]
        for entry in range(size // entsize):
            name_offset, = struct.unpack_from("<I", data, offset + entry * entsize)
            end = strings.find(b"\0", name_offset)
            names.append(strings[name_offset:end].decode("utf-8", "replace"))
    return names


def audio_symbols(names):
    return sorted({name for name in names if AUDIO_SYMBOL.search(name)})


def main(argv):
    if len(argv) != 2:
        print(__doc__.strip().splitlines()[-1])
        return 2
    with open(argv[1], "rb") as handle:
        names = elf_symbols(handle.read())
    if not names:
        print(f"{argv[1]}: no symbol table, cannot check for audio code")
        return 1
    found = audio_symbols(names)
    if found:
        print(f"{argv[1]} links audio code, which the EEGO A4 must not carry:")
        for name in found[:40]:
            print(f"  {name}")
        return 1
    print(f"{argv[1]}: no audio symbol among {len(names)} symbols")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
