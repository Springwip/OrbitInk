"""exFAT cluster accounting for the SdFat cut tests (FSCK-ex).

fsck.exfat says whether a volume is consistent, not how many clusters a cut leaked, nor
whether a cluster that a live entry uses is marked free (the next write would hand it to
another file). This walks the directory tree of an exFAT image and compares the clusters its
entries use with the allocation bitmap:

- leak: set in the bitmap, used by no entry (lost space, reclaimed by a card check);
- used_but_free: used by an entry, free in the bitmap (danger: two files could share it);
- crosslinked: used by two entries (XLINK-ex: a stale stream entry still pointing at the
  clusters of a live folder);
- stray_streams: stream entries (0xC0) without their file entry (0x85).

Written after the control thread's tool (orbitink-next/controle-beta3/outils/exfat_leak.py).
"""
from __future__ import annotations

import struct
from dataclasses import dataclass


@dataclass
class Accounting:
    leak: int
    used_but_free: int
    crosslinked: int
    stray_streams: int
    cluster_bytes: int


def account(path) -> Accounting:
    data = open(path, "rb").read()
    fat_offset, _fat_length, heap_offset, cluster_count, root_cluster = struct.unpack_from("<IIIII", data, 80)
    sector_bytes = 1 << data[108]
    cluster_bytes = sector_bytes << data[109]

    def cluster(n: int) -> bytes:
        start = heap_offset * sector_bytes + (n - 2) * cluster_bytes
        return data[start:start + cluster_bytes]

    def fat(n: int) -> int:
        return struct.unpack_from("<I", data, fat_offset * sector_bytes + n * 4)[0]

    def chain(first: int, length: int, contiguous: bool) -> list[int]:
        if first < 2:
            return []
        if contiguous:
            return list(range(first, first + max(1, -(-length // cluster_bytes)))) if length else []
        out = []
        n = first
        while 2 <= n < cluster_count + 2 and len(out) <= cluster_count:
            out.append(n)
            n = fat(n)
        return out

    used: dict[int, list[str]] = {}
    bitmap = None
    stray = 0

    def mark(clusters, owner):
        for c in clusters:
            used.setdefault(c, []).append(owner)

    def walk(clusters, name):
        nonlocal bitmap, stray
        mark(clusters, name)
        entries = b"".join(cluster(c) for c in clusters)
        i = 0
        while i + 32 <= len(entries):
            kind = entries[i]
            if kind == 0:
                break
            if kind == 0x81:  # allocation bitmap
                first, length = struct.unpack_from("<IQ", entries, i + 20)
                mark(chain(first, length, True), "bitmap")
                bitmap = (first, length)
            elif kind == 0x82:  # up-case table
                first, length = struct.unpack_from("<IQ", entries, i + 20)
                mark(chain(first, length, True), "upcase")
            elif kind == 0x85:  # file entry, then its stream entry and names
                secondary = entries[i + 1]
                attributes = struct.unpack_from("<H", entries, i + 4)[0]
                if i + 64 <= len(entries) and entries[i + 32] == 0xC0:
                    flags = entries[i + 33]
                    first, length = struct.unpack_from("<IQ", entries, i + 52)
                    owned = chain(first, length, bool(flags & 2))
                    owner = f"{name}/@{i}"
                    if attributes & 0x10:
                        walk(owned, owner)
                    else:
                        mark(owned, owner)
                i += 32 * (1 + secondary)
                continue
            elif kind == 0xC0:
                stray += 1
            i += 32

    walk(chain(root_cluster, 0, False), "")
    if bitmap is None:
        raise ValueError(f"{path}: no allocation bitmap entry in the root directory")
    first, length = bitmap
    bits = b"".join(cluster(c) for c in chain(first, length, True))[:length]
    allocated = {c + 2 for c in range(cluster_count) if bits[c // 8] >> (c % 8) & 1}
    return Accounting(
        leak=len(allocated - set(used)),
        used_but_free=len(set(used) - allocated),
        crosslinked=sum(1 for owners in used.values() if len(owners) > 1),
        stray_streams=stray,
        cluster_bytes=cluster_bytes,
    )
