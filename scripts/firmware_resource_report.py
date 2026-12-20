#!/usr/bin/env python3
"""Measure the memory a firmware ELF reserves, and compare two builds.

Reads the ELF directly (no extra Python package) and reports:

  - the size of each memory region: code in IRAM, initialised and zeroed data in
    internal RAM (DRAM), code and constants in flash, and zeroed data in PSRAM;
  - the stack frame each Xtensa function reserves, read from its `entry`
    instruction (windowed ABI: `entry a1, N` reserves N bytes), largest first;
  - optionally `sizeof` of named classes, through the toolchain's GDB.

A frame is the cost of one function, not of a call path: the margin a task
really keeps can only be read on the device (stack high-water marks).

Usage:
  python3 scripts/firmware_resource_report.py .pio/build/eego_a4/firmware.elf \\
      [--json out.json] [--compare before.json] [--top 25] \\
      [--sizeof EpubReaderActivity --sizeof ActivityManager] [--gdb PATH] [--summary FILE]
"""

from __future__ import annotations

import argparse
import glob
import json
import os
import shutil
import struct
import subprocess
import sys

# Section name prefixes -> region. ESP32-S3 linker script names (ESP-IDF 5).
REGIONS = (
    ("iram", (".iram0.text", ".iram0.vectors", ".iram0.data", ".iram0.bss")),
    ("dram_data", (".dram0.data",)),
    ("dram_bss", (".dram0.bss", ".noinit")),
    ("flash_text", (".flash.text",)),
    ("flash_rodata", (".flash.rodata", ".flash.appdesc", ".flash.rodata_noload")),
    ("psram_bss", (".ext_ram.bss", ".ext_ram.data", ".ext_ram_noinit")),
    ("rtc", (".rtc.", ".rtc_noinit", ".rtc_fast", ".rtc_slow")),
)

SHT_SYMTAB = 2
SHT_NOBITS = 8
SHF_EXECINSTR = 0x4
STT_FUNC = 2


class Elf32:
    """Just enough of an ELF32 little-endian reader: sections and the symbol table."""

    def __init__(self, path: str):
        with open(path, "rb") as handle:
            self.data = handle.read()
        if self.data[:4] != b"\x7fELF" or self.data[4] != 1 or self.data[5] != 1:
            raise ValueError(f"{path}: not a 32-bit little-endian ELF")
        (shoff,) = struct.unpack_from("<I", self.data, 0x20)
        shentsize, shnum, shstrndx = struct.unpack_from("<HHH", self.data, 0x2E)
        raw = [struct.unpack_from("<IIIIIIIIII", self.data, shoff + i * shentsize) for i in range(shnum)]
        names_off = raw[shstrndx][4]
        self.sections = []
        for name, stype, flags, addr, offset, size, link, _info, _align, entsize in raw:
            self.sections.append(
                {
                    "name": self._cstr(names_off + name),
                    "type": stype,
                    "flags": flags,
                    "addr": addr,
                    "offset": offset,
                    "size": size,
                    "link": link,
                    "entsize": entsize,
                }
            )

    def _cstr(self, offset: int) -> str:
        end = self.data.index(b"\0", offset)
        return self.data[offset:end].decode("utf-8", errors="replace")

    def functions(self):
        for sec in self.sections:
            if sec["type"] != SHT_SYMTAB:
                continue
            strtab = self.sections[sec["link"]]["offset"]
            for i in range(sec["size"] // 16):
                name, value, _size, info, _other, _shndx = struct.unpack_from("<IIIBBH", self.data, sec["offset"] + i * 16)
                if info & 0xF == STT_FUNC and value:
                    yield self._cstr(strtab + name), value

    def bytes_at(self, addr: int, count: int) -> bytes | None:
        for sec in self.sections:
            if sec["type"] == SHT_NOBITS or not sec["flags"] & SHF_EXECINSTR:
                continue
            if sec["addr"] <= addr < sec["addr"] + sec["size"]:
                start = sec["offset"] + addr - sec["addr"]
                return self.data[start : start + count]
        return None


def regions(elf: Elf32) -> dict[str, int]:
    out = {name: 0 for name, _ in REGIONS}
    for sec in elf.sections:
        if not sec["size"] or not sec["addr"]:
            continue
        for region, prefixes in REGIONS:
            if sec["name"].startswith(prefixes):
                out[region] += sec["size"]
                break
    return out


def stack_frames(elf: Elf32) -> dict[str, int]:
    frames: dict[str, int] = {}
    for name, addr in elf.functions():
        code = elf.bytes_at(addr, 3)
        # Xtensa `entry as, imm`: byte0 = 0x36, low nibble of byte1 = register (a1 = 1),
        # imm12 = (byte1 >> 4) | (byte2 << 4), frame = imm12 * 8 bytes.
        if code and len(code) == 3 and code[0] == 0x36 and code[1] & 0x0F == 1:
            # Static functions can share a name: keep the largest frame under that name.
            frames[name] = max(frames.get(name, 0), ((code[1] >> 4) | (code[2] << 4)) * 8)
    return frames


def demangle(names: list[str]) -> dict[str, str]:
    tool = shutil.which("c++filt")
    if not tool or not names:
        return {n: n for n in names}
    proc = subprocess.run([tool], input="\n".join(names), capture_output=True, text=True)
    out = proc.stdout.splitlines()
    return dict(zip(names, out)) if len(out) == len(names) else {n: n for n in names}


def find_gdb(explicit: str | None) -> str | None:
    if explicit:
        return explicit
    found = shutil.which("xtensa-esp32s3-elf-gdb")
    if found:
        return found
    pattern = os.path.expanduser("~/.platformio/packages/tool-xtensa-esp-elf-gdb/bin/xtensa-esp32s3-elf-gdb")
    matches = glob.glob(pattern)
    return matches[0] if matches else None


def class_sizes(elf_path: str, classes: list[str], gdb: str | None) -> dict[str, int | None]:
    if not classes:
        return {}
    if gdb is None:
        sys.stderr.write("firmware_resource_report: no Xtensa GDB found, sizeof skipped\n")
        return {c: None for c in classes}
    args = [gdb, "-batch", "-nx", elf_path]
    for c in classes:
        args += ["-ex", f"print sizeof({c})"]
    proc = subprocess.run(args, capture_output=True, text=True)
    values = [line.split("=", 1)[1].strip() for line in proc.stdout.splitlines() if line.startswith("$")]
    out: dict[str, int | None] = {}
    for c, v in zip(classes, values + [None] * len(classes)):
        out[c] = int(v) if v and v.isdigit() else None
    return out


def measure(elf_path: str, classes: list[str], gdb: str | None) -> dict:
    elf = Elf32(elf_path)
    return {
        "elf": os.path.abspath(elf_path),
        "regions": regions(elf),
        "frames": stack_frames(elf),
        "sizeof": class_sizes(elf_path, classes, gdb),
    }


def _delta(after: int | None, before: int | None) -> str:
    if after is None or before is None:
        return ""
    d = after - before
    return f" ({'+' if d > 0 else ''}{d})" if d else " (=)"


def render(m: dict, before: dict | None, top: int) -> str:
    out = ["## Firmware memory (from the ELF)", "", f"`{m['elf']}`", ""]
    out += ["| Region | Bytes |", "|---|---:|"]
    for region, size in m["regions"].items():
        prev = before["regions"].get(region) if before else None
        out.append(f"| {region} | {size:,}{_delta(size, prev)} |")
    out.append("")
    if m["sizeof"]:
        out += ["| Class | sizeof |", "|---|---:|"]
        for c, size in m["sizeof"].items():
            prev = before.get("sizeof", {}).get(c) if before else None
            out.append(f"| `{c}` | {size if size is not None else 'n/a'}{_delta(size, prev)} |")
        out.append("")
    frames = m["frames"]
    names = sorted(frames, key=lambda n: (-frames[n], n))[:top]
    if before:
        prev = before["frames"]
        changed = sorted(
            (n for n in frames if n in prev and frames[n] != prev[n]), key=lambda n: -(frames[n] - prev[n])
        )
        names = list(dict.fromkeys(names + changed[:top]))
    pretty = demangle(names)
    out += [f"Largest stack frames (one function each; a call path adds them up). {len(frames)} functions read.", ""]
    out += ["| Frame (bytes) | Function |", "|---:|---|"]
    for n in names:
        prev = before["frames"].get(n) if before else None
        out.append(f"| {frames[n]}{_delta(frames[n], prev)} | `{pretty[n][:160]}` |")
    return "\n".join(out)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("elf")
    parser.add_argument("--json", default=None, help="write the measures to this file")
    parser.add_argument("--compare", default=None, help="measures of an earlier build (--json output)")
    parser.add_argument("--top", type=int, default=25)
    parser.add_argument("--sizeof", action="append", default=[], metavar="CLASS")
    parser.add_argument("--gdb", default=None)
    parser.add_argument("--summary", default=None)
    args = parser.parse_args(argv)

    m = measure(args.elf, args.sizeof, find_gdb(args.gdb) if args.sizeof else None)
    before = None
    if args.compare:
        with open(args.compare, encoding="utf-8") as handle:
            before = json.load(handle)
    text = render(m, before, args.top)
    print(text)
    if args.json:
        with open(args.json, "w", encoding="utf-8") as handle:
            json.dump(m, handle, indent=1, sort_keys=True)
    if args.summary:
        with open(args.summary, "a", encoding="utf-8") as handle:
            handle.write(text + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
