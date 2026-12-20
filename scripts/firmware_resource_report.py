#!/usr/bin/env python3
"""Measure the memory a firmware ELF reserves, and compare two builds.

Reads the ELF directly (no extra Python package) and reports:

  - the size of each memory region: code in IRAM, initialised and zeroed data in
    internal RAM (DRAM), code and constants in flash, and zeroed data in PSRAM;
  - the stack frame each function reserves, largest first: on Xtensa (A4) from
    its `entry` instruction (windowed ABI: `entry a1, N` reserves N bytes), on
    RISC-V (Metalio) from the prologue instructions that lower sp;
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
        (self.machine,) = struct.unpack_from("<H", self.data, 0x12)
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
                name, value, size, info, _other, _shndx = struct.unpack_from("<IIIBBH", self.data, sec["offset"] + i * 16)
                if info & 0xF == STT_FUNC and value:
                    yield self._cstr(strtab + name), value, size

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


EM_XTENSA = 94
EM_RISCV = 243


def xtensa_frame(code: bytes) -> int | None:
    # `entry as, imm`: byte0 = 0x36, low nibble of byte1 = register (a1 = 1),
    # imm12 = (byte1 >> 4) | (byte2 << 4), frame = imm12 * 8 bytes.
    if len(code) >= 3 and code[0] == 0x36 and code[1] & 0x0F == 1:
        return ((code[1] >> 4) | (code[2] << 4)) * 8
    return None


def _signed(value: int, bits: int) -> int:
    return value - (1 << bits) if value & (1 << (bits - 1)) else value


def _cm_push_adjust(half: int) -> int:
    # Zcmp `cm.push {ra, s0-sN}, -adj` (RV32): rlist in bits 7:4, extra 16-byte steps in bits 3:2.
    rlist, spimm = (half >> 4) & 0xF, (half >> 2) & 0x3
    regs = 13 if rlist == 15 else rlist - 3
    return (regs * 4 + 15) // 16 * 16 + spimm * 16


def riscv_frame(code: bytes, max_instructions: int = 10) -> int | None:
    """Bytes the prologue takes off sp, read from the first instructions.

    Follows `cm.push`, `addi sp, sp, -N`, `c.addi16sp`, `c.addi sp` and the
    large-frame form that builds the size in a register (`lui`/`c.lui`/`li`
    then `addi`) and adds it to sp (`add`/`c.add`/`sub`). Other instructions
    in between (register saves) are skipped. None when nothing lowers sp.
    """
    regs: dict[int, int] = {}
    frame, pos, seen = 0, 0, False
    for _ in range(max_instructions):
        if pos + 2 > len(code):
            break
        half = code[pos] | (code[pos + 1] << 8)
        if half & 0x3 != 0x3:
            pos += 2
            op, funct3, rd = half & 0x3, half >> 13, (half >> 7) & 0x1F
            imm6 = _signed((((half >> 12) & 1) << 5) | ((half >> 2) & 0x1F), 6)
            if half & 0xFF03 == 0xB802:
                frame, seen = frame + _cm_push_adjust(half), True
            elif op == 1 and funct3 == 0b011 and rd == 2:  # c.addi16sp
                imm = (
                    (((half >> 12) & 1) << 9)
                    | (((half >> 6) & 1) << 4)
                    | (((half >> 5) & 1) << 6)
                    | (((half >> 3) & 3) << 7)
                    | (((half >> 2) & 1) << 5)
                )
                frame, seen = frame - _signed(imm, 10), True
            elif op == 1 and funct3 == 0b011 and rd not in (0, 2):  # c.lui
                regs[rd] = imm6 << 12
            elif op == 1 and funct3 == 0b010 and rd:  # c.li
                regs[rd] = imm6
            elif op == 1 and funct3 == 0b000 and rd == 2:  # c.addi sp
                frame, seen = frame - imm6, True
            elif op == 1 and funct3 == 0b000 and rd in regs:  # c.addi
                regs[rd] += imm6
            elif op == 2 and (half >> 12) == 0b1001 and rd == 2 and ((half >> 2) & 0x1F) in regs:  # c.add sp, rs2
                frame, seen = frame - regs[(half >> 2) & 0x1F], True
            continue
        if pos + 4 > len(code):
            break
        word = int.from_bytes(code[pos : pos + 4], "little")
        pos += 4
        opcode, rd, funct3, rs1 = word & 0x7F, (word >> 7) & 0x1F, (word >> 12) & 0x7, (word >> 15) & 0x1F
        rs2, funct7 = (word >> 20) & 0x1F, word >> 25
        if opcode == 0x37 and rd:  # lui
            regs[rd] = _signed(word & 0xFFFFF000, 32)
        elif opcode == 0x13 and funct3 == 0:  # addi
            imm = _signed(word >> 20, 12)
            if rd == 2 and rs1 == 2:
                frame, seen = frame - imm, True
            elif rs1 == 0 and rd:
                regs[rd] = imm
            elif rs1 in regs and rd:
                regs[rd] = regs[rs1] + imm
        elif opcode == 0x33 and funct3 == 0 and rd == 2 and rs1 == 2 and rs2 in regs:
            if funct7 == 0:  # add sp, sp, rs2
                frame, seen = frame - regs[rs2], True
            elif funct7 == 0x20:  # sub sp, sp, rs2
                frame, seen = frame + regs[rs2], True
    return frame if seen and frame > 0 else None


def stack_frames(elf: Elf32) -> dict[str, int]:
    decode = riscv_frame if elf.machine == EM_RISCV else xtensa_frame
    frames: dict[str, int] = {}
    for name, addr, size in elf.functions():
        # Never read past the function: a tiny leaf must not borrow its neighbour's prologue.
        code = elf.bytes_at(addr, min(size, 40) if size else 40)
        frame = decode(code) if code else None
        if frame is not None:
            # Static functions can share a name: keep the largest frame under that name.
            frames[name] = max(frames.get(name, 0), frame)
    return frames


def demangle(names: list[str]) -> dict[str, str]:
    tool = shutil.which("c++filt")
    if not tool or not names:
        return {n: n for n in names}
    proc = subprocess.run([tool], input="\n".join(names), capture_output=True, text=True)
    out = proc.stdout.splitlines()
    return dict(zip(names, out)) if len(out) == len(names) else {n: n for n in names}


def find_gdb(explicit: str | None, machine: int = EM_XTENSA) -> str | None:
    if explicit:
        return explicit
    name, package = (
        ("riscv32-esp-elf-gdb", "tool-riscv32-esp-elf-gdb")
        if machine == EM_RISCV
        else ("xtensa-esp32s3-elf-gdb", "tool-xtensa-esp-elf-gdb")
    )
    found = shutil.which(name)
    if found:
        return found
    matches = glob.glob(os.path.expanduser(f"~/.platformio/packages/{package}/bin/{name}"))
    return matches[0] if matches else None


def class_sizes(elf_path: str, classes: list[str], gdb: str | None) -> dict[str, int | None]:
    if not classes:
        return {}
    if gdb is None:
        sys.stderr.write("firmware_resource_report: no GDB for this ELF found, sizeof skipped\n")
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

    m = measure(args.elf, args.sizeof, find_gdb(args.gdb, Elf32(args.elf).machine) if args.sizeof else None)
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
