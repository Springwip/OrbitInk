"""Analyses de contenu : otadata, statistiques de zones, indices dans le firmware."""

from __future__ import annotations

import hashlib
import math
import re
import struct
import zlib
from collections import Counter


def region_stats(data: bytes) -> dict:
    """Taux d'octets effacés (0xFF) et entropie : aide à repérer zone vide ou chiffrée."""
    if not data:
        return {"size": 0}
    counts = Counter(data)
    n = len(data)
    entropy = -sum(c / n * math.log2(c / n) for c in counts.values())
    return {
        "size": n,
        "sha256": hashlib.sha256(data).hexdigest(),
        "erased_ratio": round(counts.get(0xFF, 0) / n, 4),
        "zero_ratio": round(counts.get(0x00, 0) / n, 4),
        "entropy_bits_per_byte": round(entropy, 3),
    }


def parse_otadata(blob: bytes, ota_count: int) -> dict:
    """Deux enregistrements esp_ota_select_entry_t (secteur 0 et secteur 1)."""
    states = {0: "new", 1: "pending_verify", 2: "valid", 3: "invalid", 4: "aborted", 0xFFFFFFFF: "undefined"}
    entries = []
    for i in range(2):
        rec = blob[i * 0x1000 : i * 0x1000 + 32]
        if len(rec) < 32:
            break
        seq, label, state, crc = struct.unpack("<I20sII", rec)
        crc_ok = (zlib.crc32(struct.pack("<I", seq), 0xFFFFFFFF) & 0xFFFFFFFF) == crc
        entries.append(
            {
                "sector": i,
                "ota_seq": None if seq == 0xFFFFFFFF else seq,
                "state": states.get(state, f"0x{state:X}"),
                "crc_ok": crc_ok if seq != 0xFFFFFFFF else None,
            }
        )
    valid = [e for e in entries if e["ota_seq"] is not None and e["crc_ok"] and e["state"] not in ("invalid", "aborted")]
    active = None
    if valid and ota_count:
        best = max(valid, key=lambda e: e["ota_seq"])
        active = f"ota_{(best['ota_seq'] - 1) % ota_count}"
    return {"entries": entries, "active_slot": active, "note": None if valid else "aucun choix OTA : démarrage sur ota_0 ou factory"}


_PRINTABLE = re.compile(rb"[\x20-\x7e]{6,}")


def find_hints(data: bytes, patterns: dict[str, list[bytes]], limit: int = 12) -> dict[str, list[str]]:
    """Cherche des chaînes révélatrices (référence de dalle, versions, composants)."""
    found: dict[str, list[str]] = {}
    for cat, pats in patterns.items():
        hits: list[str] = []
        for pat in pats:
            for m in re.finditer(pat, data):
                s = m.group(0).decode("ascii", "replace")
                if s not in hits:
                    hits.append(s)
                if len(hits) >= limit:
                    break
        if hits:
            found[cat] = hits[:limit]
    return found


def printable_strings(data: bytes, min_len: int = 6) -> list[str]:
    return [m.group(0).decode("ascii") for m in re.finditer(rb"[\x20-\x7e]{%d,}" % min_len, data)]
