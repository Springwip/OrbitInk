"""Analyse hors ligne des images ESP-IDF (bootloader et applications).

Format : https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/system/app_image_format.html
"""

from __future__ import annotations

import hashlib
import struct

IMAGE_MAGIC = 0xE9
CHECKSUM_MAGIC = 0xEF
APP_DESC_MAGIC = 0xABCD5432
BOOTLOADER_DESC_MAGIC = 0x50
S31_IMAGE_CHIP_ID = 32  # esptool : ESP32S31ROM.IMAGE_CHIP_ID

FLASH_MODES = {0: "QIO", 1: "QOUT", 2: "DIO", 3: "DOUT", 4: "FAST_READ", 5: "SLOW_READ"}
FLASH_SIZES = {0x00: "1MB", 0x10: "2MB", 0x20: "4MB", 0x30: "8MB", 0x40: "16MB", 0x50: "32MB", 0x60: "64MB", 0x70: "128MB"}


def _cstr(b: bytes) -> str:
    return b.split(b"\x00", 1)[0].decode("utf-8", "replace")


def parse_app_desc(seg: bytes) -> dict | None:
    if len(seg) < 256:
        return None
    fields = struct.unpack("<II8s32s32s16s16s32s32sHHB3s72s", seg[:256])
    if fields[0] != APP_DESC_MAGIC:
        return None
    return {
        "secure_version": fields[1],
        "version": _cstr(fields[3]),
        "project_name": _cstr(fields[4]),
        "time": _cstr(fields[5]),
        "date": _cstr(fields[6]),
        "idf_ver": _cstr(fields[7]),
        "app_elf_sha256": fields[8].hex(),
        "min_efuse_blk_rev_full": f"{fields[9] // 100}.{fields[9] % 100}",
        "max_efuse_blk_rev_full": f"{fields[10] // 100}.{fields[10] % 100}",
        "mmu_page_size": f"{2 ** fields[11] // 1024} Ko" if fields[11] else None,
    }


def parse_bootloader_desc(seg: bytes) -> dict | None:
    if len(seg) < 80 or seg[0] != BOOTLOADER_DESC_MAGIC:
        return None
    _magic, _r1, version, idf, dt, _r2 = struct.unpack("<B3sI32s24s16s", seg[:80])
    return {"version": version, "idf_ver": _cstr(idf), "date_time": _cstr(dt)}


def parse_image(data: bytes, max_len: int | None = None) -> dict:
    """Décode l'en-tête et les segments ; vérifie la somme et le SHA-256 ajouté."""
    if len(data) < 24 or data[0] != IMAGE_MAGIC:
        return {"valid": False, "error": "signature d'image 0xE9 absente"}
    limit = min(len(data), max_len or len(data))
    magic, nseg, mode, size_freq, entry = struct.unpack("<BBBBI", data[:8])
    wp_pin = data[8]
    chip_id, _deprecated, min_rev_full, max_rev_full = struct.unpack("<HBHH", data[12:19])
    hash_appended = data[23] == 1
    info: dict = {
        "valid": False,
        "segments": nseg,
        "flash_mode": FLASH_MODES.get(mode, f"0x{mode:02x}"),
        "flash_size": FLASH_SIZES.get(size_freq & 0xF0, f"0x{size_freq & 0xF0:02x}"),
        "flash_freq_code": size_freq & 0x0F,
        "entry": f"0x{entry:08X}",
        "wp_pin": wp_pin,
        "chip_id": chip_id,
        "chip_is_s31": chip_id == S31_IMAGE_CHIP_ID,
        "min_chip_rev": f"{min_rev_full // 100}.{min_rev_full % 100}",
        "max_chip_rev": f"{max_rev_full // 100}.{max_rev_full % 100}",
        "hash_appended": hash_appended,
    }
    if not 0 < nseg <= 16:
        info["error"] = f"nombre de segments invalide ({nseg})"
        return info
    pos = 24
    checksum = CHECKSUM_MAGIC
    segs = []
    first = b""
    for i in range(nseg):
        if pos + 8 > limit:
            info["error"] = "image tronquée (en-tête de segment)"
            return info
        load, length = struct.unpack("<II", data[pos : pos + 8])
        body = data[pos + 8 : pos + 8 + length]
        if len(body) != length or pos + 8 + length > limit:
            info["error"] = f"image tronquée (segment {i})"
            return info
        if i == 0:
            first = body
        for b in body:
            checksum ^= b
        segs.append({"load_addr": f"0x{load:08X}", "length": length})
        pos += 8 + length
    pad = 15 - (pos % 16)
    pos += pad
    if pos >= limit:
        info["error"] = "image tronquée (somme de contrôle)"
        return info
    info["checksum_ok"] = data[pos] == checksum
    pos += 1
    if hash_appended:
        if pos + 32 > limit:
            info["error"] = "image tronquée (SHA-256)"
            return info
        info["sha256_ok"] = hashlib.sha256(data[:pos]).digest() == data[pos : pos + 32]
        info["image_sha256"] = data[pos : pos + 32].hex()
        pos += 32
    info["length"] = pos
    info["segment_table"] = segs
    info["app_desc"] = parse_app_desc(first)
    info["bootloader_desc"] = parse_bootloader_desc(first)
    info["valid"] = bool(info["checksum_ok"] and info.get("sha256_ok", True))
    return info


def find_bootloader(image: bytes, offsets=(0x2000, 0x0, 0x1000)) -> tuple[int, dict] | None:
    """L'ESP32-S31 place le bootloader à 0x2000 (deux secteurs réservés)."""
    for off in offsets:
        if off < len(image) and image[off] == IMAGE_MAGIC:
            info = parse_image(image[off : off + 0x10000])
            if "error" not in info or info.get("segments"):
                return off, info
    return None
