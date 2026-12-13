"""Analyse hors ligne de la table des partitions ESP-IDF (format binaire)."""

from __future__ import annotations

import hashlib
import struct
from dataclasses import asdict, dataclass

ENTRY_SIZE = 32
TABLE_MAX = 0xC00  # ESP-IDF : 3 Ko au maximum
MAGIC = b"\xaa\x50"
MD5_MAGIC = b"\xeb\xeb"

TYPES = {0x00: "app", 0x01: "data", 0x02: "bootloader", 0x03: "partition_table"}
APP_SUBTYPES = {0x00: "factory", 0x20: "test", **{0x10 + i: f"ota_{i}" for i in range(16)}}
DATA_SUBTYPES = {
    0x00: "ota",
    0x01: "phy",
    0x02: "nvs",
    0x03: "coredump",
    0x04: "nvs_keys",
    0x05: "efuse",
    0x06: "undefined",
    0x80: "esphttpd",
    0x81: "fat",
    0x82: "spiffs",
    0x83: "littlefs",
}


class PartitionTableError(ValueError):
    pass


@dataclass
class Partition:
    label: str
    type: str
    subtype: str
    offset: int
    size: int
    encrypted: bool
    readonly: bool
    type_id: int
    subtype_id: int

    def to_dict(self) -> dict:
        d = asdict(self)
        d["offset_hex"] = f"0x{self.offset:X}"
        d["size_hex"] = f"0x{self.size:X}"
        return d


@dataclass
class PartitionTable:
    offset: int
    partitions: list[Partition]
    md5_present: bool
    md5_ok: bool | None
    problems: list[str]

    def by_label(self, label: str) -> Partition | None:
        return next((p for p in self.partitions if p.label == label), None)

    def by_subtype(self, type_: str, subtype: str) -> list[Partition]:
        return [p for p in self.partitions if p.type == type_ and p.subtype == subtype]

    def to_dict(self) -> dict:
        return {
            "offset": f"0x{self.offset:X}",
            "partitions": [p.to_dict() for p in self.partitions],
            "md5_present": self.md5_present,
            "md5_ok": self.md5_ok,
            "problems": self.problems,
        }

    def to_csv(self) -> str:
        lines = ["# Name, Type, SubType, Offset, Size, Flags"]
        for p in self.partitions:
            flags = ":".join(f for f, on in (("encrypted", p.encrypted), ("readonly", p.readonly)) if on)
            lines.append(f"{p.label}, {p.type}, {p.subtype}, 0x{p.offset:X}, 0x{p.size:X}, {flags}")
        return "\n".join(lines) + "\n"


def _subtype_name(type_id: int, sub: int) -> str:
    if type_id == 0x00:
        return APP_SUBTYPES.get(sub, f"0x{sub:02x}")
    if type_id == 0x01:
        return DATA_SUBTYPES.get(sub, f"0x{sub:02x}")
    return f"0x{sub:02x}"


def parse_table(blob: bytes, offset: int = 0, flash_size: int | None = None) -> PartitionTable:
    """Décode une table commençant au début de ``blob``."""
    if blob[:2] != MAGIC:
        raise PartitionTableError("signature 0xAA50 absente : pas de table à cet endroit")
    parts: list[Partition] = []
    problems: list[str] = []
    md5_present = False
    md5_ok: bool | None = None
    pos = 0
    while pos + ENTRY_SIZE <= min(len(blob), TABLE_MAX):
        entry = blob[pos : pos + ENTRY_SIZE]
        if entry[:2] == MAGIC:
            type_id, sub, p_off, p_size = struct.unpack("<BBII", entry[2:12])
            raw_label = entry[12:28].split(b"\x00", 1)[0]
            label = raw_label.decode("ascii", "replace")
            (flags,) = struct.unpack("<I", entry[28:32])
            parts.append(
                Partition(
                    label=label,
                    type=TYPES.get(type_id, f"0x{type_id:02x}"),
                    subtype=_subtype_name(type_id, sub),
                    offset=p_off,
                    size=p_size,
                    encrypted=bool(flags & 1),
                    readonly=bool(flags & 2),
                    type_id=type_id,
                    subtype_id=sub,
                )
            )
        elif entry[:2] == MD5_MAGIC:
            md5_present = True
            expected = entry[16:32]
            md5_ok = hashlib.md5(blob[:pos]).digest() == expected
            if not md5_ok:
                problems.append("somme MD5 de la table incorrecte")
            pos += ENTRY_SIZE
            break
        elif entry == b"\xff" * ENTRY_SIZE:
            break
        else:
            problems.append(f"entrée illisible à +0x{pos:X}")
            break
        pos += ENTRY_SIZE
    if not parts:
        raise PartitionTableError("table vide")

    labels = [p.label for p in parts]
    for dup in sorted({x for x in labels if labels.count(x) > 1}):
        problems.append(f"étiquette en double : {dup}")
    ordered = sorted(parts, key=lambda p: p.offset)
    for a, b in zip(ordered, ordered[1:]):
        if a.offset + a.size > b.offset:
            problems.append(f"chevauchement : {a.label} et {b.label}")
    for p in parts:
        if p.type == "app" and p.offset % 0x10000:
            problems.append(f"{p.label} : partition app non alignée sur 64 Ko")
        elif p.offset % 0x1000:
            problems.append(f"{p.label} : partition non alignée sur 4 Ko")
        if flash_size and p.offset + p.size > flash_size:
            problems.append(f"{p.label} : dépasse la taille de la flash")
    return PartitionTable(offset, parts, md5_present, md5_ok, problems)


def find_table(image: bytes, preferred: int = 0x8000, flash_size: int | None = None) -> PartitionTable:
    """Cherche la table à l'adresse habituelle puis sur chaque secteur de 4 Ko."""
    candidates = [preferred] + [o for o in range(0x1000, min(len(image), 0x100000), 0x1000) if o != preferred]
    last_error = "aucune signature de table trouvée dans le premier mégaoctet"
    for off in candidates:
        if off + 2 > len(image) or image[off : off + 2] != MAGIC:
            continue
        try:
            return parse_table(image[off : off + TABLE_MAX], off, flash_size)
        except PartitionTableError as e:
            last_error = f"0x{off:X} : {e}"
    raise PartitionTableError(last_error)


def compare_with_reference(table: PartitionTable, reference: list[tuple]) -> list[str]:
    """Différences entre la table lue et celle publiée par le fabricant."""
    diffs = []
    ref_labels = {r[0] for r in reference}
    for label, type_, sub, off, size in reference:
        p = table.by_label(label)
        if p is None:
            diffs.append(f"{label} absente de l'appareil")
            continue
        if (p.type, p.subtype, p.offset, p.size) != (type_, sub, off, size):
            diffs.append(
                f"{label} : appareil {p.type}/{p.subtype} 0x{p.offset:X}+0x{p.size:X}, "
                f"fabricant {type_}/{sub} 0x{off:X}+0x{size:X}"
            )
    for p in table.partitions:
        if p.label not in ref_labels:
            diffs.append(f"{p.label} présente sur l'appareil mais pas dans la table publiée")
    return diffs
