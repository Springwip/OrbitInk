"""Lecture hors ligne d'une partition NVS ESP-IDF (non chiffrée).

Les valeurs brutes peuvent contenir des secrets (mots de passe Wi-Fi, jetons,
identifiants). Elles ne sont écrites que dans le dossier ``brut/``. Les rapports
partageables n'en reprennent que la structure (voir redact.py).
"""

from __future__ import annotations

import struct
import zlib
from dataclasses import dataclass, field

PAGE_SIZE = 4096
ENTRY_SIZE = 32
ENTRIES_PER_PAGE = 126
FIRST_ENTRY_OFFSET = 64

PAGE_STATES = {
    0xFFFFFFFF: "vide",
    0xFFFFFFFE: "active",
    0xFFFFFFFC: "pleine",
    0xFFFFFFF8: "en libération",
    0xFFFFFFF0: "corrompue",
}
TYPES = {
    0x01: "u8",
    0x11: "i8",
    0x02: "u16",
    0x12: "i16",
    0x04: "u32",
    0x14: "i32",
    0x08: "u64",
    0x18: "i64",
    0x21: "string",
    0x41: "blob",  # format v1
    0x42: "blob_data",
    0x48: "blob_index",
}
INT_FORMATS = {0x01: "<B", 0x11: "<b", 0x02: "<H", 0x12: "<h", 0x04: "<I", 0x14: "<i", 0x08: "<Q", 0x18: "<q"}


def _crc(data: bytes) -> int:
    # ESP-IDF : crc32_le(0xFFFFFFFF, ...) == zlib.crc32(..., 0xFFFFFFFF)
    return zlib.crc32(data, 0xFFFFFFFF) & 0xFFFFFFFF


@dataclass
class NvsEntry:
    namespace: str
    key: str
    type: str
    value: object
    size: int
    page: int
    crc_ok: bool

    def to_dict(self, with_value: bool = True) -> dict:
        d = {"namespace": self.namespace, "key": self.key, "type": self.type, "size": self.size, "crc_ok": self.crc_ok}
        if with_value:
            v = self.value
            d["value"] = v.hex() if isinstance(v, (bytes, bytearray)) else v
        return d


@dataclass
class NvsResult:
    pages: list[dict] = field(default_factory=list)
    entries: list[NvsEntry] = field(default_factory=list)
    problems: list[str] = field(default_factory=list)
    encrypted_suspected: bool = False

    def namespaces(self) -> list[str]:
        return sorted({e.namespace for e in self.entries})

    def to_dict(self, with_values: bool = True) -> dict:
        return {
            "pages": self.pages,
            "namespaces": self.namespaces(),
            "entries": [e.to_dict(with_values) for e in self.entries],
            "problems": self.problems,
            "encrypted_suspected": self.encrypted_suspected,
        }


def parse_nvs(blob: bytes) -> NvsResult:
    res = NvsResult()
    raw_entries = []  # (page, ns_index, type, span, chunk, key, data8, payload, crc_ok)
    for p in range(len(blob) // PAGE_SIZE):
        page = blob[p * PAGE_SIZE : (p + 1) * PAGE_SIZE]
        state, seq = struct.unpack("<II", page[:8])
        version = page[8]
        (hcrc,) = struct.unpack("<I", page[28:32])
        state_name = PAGE_STATES.get(state, f"inconnu (0x{state:08X})")
        info = {
            "index": p,
            "state": state_name,
            "seq": seq if state != 0xFFFFFFFF else None,
            "version": {0xFE: 2, 0xFF: 1}.get(version, version),
        }
        if state == 0xFFFFFFFF:
            res.pages.append(info)
            continue
        info["header_crc_ok"] = _crc(page[4:28]) == hcrc
        res.pages.append(info)
        if not info["header_crc_ok"]:
            res.problems.append(f"page {p} : CRC d'en-tête incorrect")
            if state not in PAGE_STATES:
                res.encrypted_suspected = True
            continue
        bitmap = page[32:64]
        i = 0
        while i < ENTRIES_PER_PAGE:
            st = (bitmap[i // 4] >> ((i % 4) * 2)) & 0x3
            if st != 0b10:  # seules les entrées « écrites » comptent
                i += 1
                continue
            off = FIRST_ENTRY_OFFSET + i * ENTRY_SIZE
            e = page[off : off + ENTRY_SIZE]
            ns, typ, span, chunk = e[0], e[1], e[2], e[3]
            (ecrc,) = struct.unpack("<I", e[4:8])
            key = e[8:24].split(b"\x00", 1)[0].decode("ascii", "replace")
            data8 = e[24:32]
            crc_ok = _crc(e[0:4] + e[8:32]) == ecrc
            if span < 1 or i + span > ENTRIES_PER_PAGE:
                res.problems.append(f"page {p} entrée {i} : longueur invalide")
                i += 1
                continue
            payload = b""
            if typ in (0x21, 0x41, 0x42):
                size, _r, dcrc = struct.unpack("<HHI", data8)
                payload = page[off + ENTRY_SIZE : off + ENTRY_SIZE * span][:size]
                if _crc(payload) != dcrc:
                    crc_ok = False
            raw_entries.append((p, ns, typ, span, chunk, key, data8, payload, crc_ok))
            i += span

    ns_names = {0: ""}
    for p, ns, typ, _s, _c, key, data8, _pl, _ok in raw_entries:
        if ns == 0 and typ == 0x01:
            ns_names[data8[0]] = key
    blob_chunks: dict[tuple, dict[int, bytes]] = {}
    for p, ns, typ, span, chunk, key, data8, payload, ok in raw_entries:
        if ns != 0 and typ == 0x42:
            blob_chunks.setdefault((ns_names.get(ns, f"#{ns}"), key), {})[chunk] = bytes(payload)
    for p, ns, typ, span, chunk, key, data8, payload, ok in raw_entries:
        if ns == 0 or typ == 0x42:
            continue
        nsn = ns_names.get(ns, f"#{ns}")
        if not ok:
            res.problems.append(f"{nsn}/{key} : CRC incorrect (entrée ignorée pour les valeurs)")
        if typ in INT_FORMATS:
            fmt = INT_FORMATS[typ]
            (val,) = struct.unpack(fmt, data8[: struct.calcsize(fmt)])
            res.entries.append(NvsEntry(nsn, key, TYPES[typ], val, struct.calcsize(fmt), p, ok))
        elif typ == 0x21:
            s = payload.rstrip(b"\x00").decode("utf-8", "replace")
            res.entries.append(NvsEntry(nsn, key, "string", s, len(payload), p, ok))
        elif typ == 0x41:
            res.entries.append(NvsEntry(nsn, key, "blob", bytes(payload), len(payload), p, ok))
        elif typ == 0x48:
            size, count, start = struct.unpack("<IBB", data8[:6])
            chunks = blob_chunks.get((nsn, key), {})
            data = b"".join(chunks.get(start + k, b"") for k in range(count))
            complete = len(data) == size
            if not complete:
                res.problems.append(f"{nsn}/{key} : blob incomplet ({len(data)}/{size} octets)")
            res.entries.append(NvsEntry(nsn, key, "blob", data, size, p, ok and complete))
        else:
            res.problems.append(f"{nsn}/{key} : type inconnu 0x{typ:02X}")
    return res
