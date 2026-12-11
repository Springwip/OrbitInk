"""Appareil simulé : image flash synthétique et faux port série parlant le protocole ROM.

Sert aux tests automatisés et au mode ``--simulation`` (démonstration complète sans
liseuse). Le faux port répond aux trames du vrai esptool : la détection de puce,
le chargement du stub, la lecture de la flash et des eFuses passent donc par le
même code (et la même garde) que sur l'appareil réel.

Toutes les données sont **inventées** : le projet s'appelle « SIMULATION » et
aucune valeur ne doit être prise pour une caractéristique de la Metalio.
"""

from __future__ import annotations

import hashlib
import struct
import zlib

from . import reference

KB = 1024
MB = 1024 * KB


# --- Construction d'une image flash synthétique --------------------------------

def _image(segments: list[tuple[int, bytes]], chip_id: int = 32, flash_size_code: int = 0x40,
           hash_appended: bool = True) -> bytes:
    hdr = struct.pack("<BBBBI", 0xE9, len(segments), 2, flash_size_code | 0x0F, 0x40000018)
    ext = struct.pack("<B3sHBHH4sB", 0xEE, b"\x00\x00\x00", chip_id, 0, 0, 99 * 100 + 99, b"\x00" * 4, 1 if hash_appended else 0)
    body = hdr + ext
    checksum = 0xEF
    for addr, data in segments:
        body += struct.pack("<II", addr, len(data)) + data
        for b in data:
            checksum ^= b
    body += b"\x00" * (15 - len(body) % 16) + bytes([checksum])
    if hash_appended:
        body += hashlib.sha256(body).digest()
    return body


def app_image(version="v2.0.90-sim", project="SIMULATION", idf="v6.1.1-sim", extra: bytes = b"") -> bytes:
    desc = struct.pack(
        "<II8s32s32s16s16s32s32sHHB3s72s",
        0xABCD5432, 0, b"", version.encode(), project.encode(), b"12:00:00", b"Dec 11 2026",
        idf.encode(), hashlib.sha256(b"elf-" + version.encode()).digest(), 0, 99 * 100 + 99, 16, b"", b"",
    )
    rodata = desc + b"\x00" * 32 + extra
    rodata += b"\x00" * (-len(rodata) % 4)
    code = bytes(range(256)) * 16
    return _image([(0x42000020, rodata), (0x40800000, code)])


def bootloader_image(idf="v6.1.1-sim") -> bytes:
    desc = struct.pack("<B3sI32s24s16s", 0x50, b"", 1, idf.encode(), b"Dec 11 2026 12:00:00", b"")
    return _image([(0x2F040000, desc + b"\x00" * 48), (0x2F050000, b"\x13" * 512)])


def partition_table(parts=reference.VENDOR_PARTITIONS, with_md5=True) -> bytes:
    types = {"app": 0, "data": 1}
    subs = {"nvs": 2, "ota": 0, "phy": 1, "spiffs": 0x82, "coredump": 3, "ota_0": 0x10, "ota_1": 0x11, "factory": 0}
    out = b""
    for label, t, s, off, size in parts:
        sub = int(s, 16) if s.startswith("0x") else subs[s]
        out += b"\xaa\x50" + struct.pack("<BBII", types[t], sub, off, size) + label.encode().ljust(16, b"\x00") + b"\x00" * 4
    if with_md5:
        out += b"\xeb\xeb" + b"\xff" * 14 + hashlib.md5(out).digest()
    return out.ljust(0xC00, b"\xff")


def _crc(b: bytes) -> int:
    return zlib.crc32(b, 0xFFFFFFFF) & 0xFFFFFFFF


def nvs_partition(items: list[tuple[str, str, str, object]], size: int = 0x4000) -> bytes:
    """Écrit une NVS v2 minimale : ``(namespace, clé, type, valeur)`` ; types u8/i32/u32/string/blob."""
    entries: list[bytes] = []
    ns_index: dict[str, int] = {}

    def entry(ns, typ, span, chunk, key, data8):
        e = bytes([ns, typ, span, chunk]) + b"\x00" * 4 + key.encode().ljust(16, b"\x00") + data8
        crc = _crc(e[0:4] + e[8:32])
        return e[:4] + struct.pack("<I", crc) + e[8:]

    for ns, key, typ, val in items:
        if ns not in ns_index:
            ns_index[ns] = len(ns_index) + 1
            entries.append(entry(0, 0x01, 1, 0xFF, ns, bytes([ns_index[ns]]) + b"\xff" * 7))
        idx = ns_index[ns]
        if typ in ("u8", "u32", "i32"):
            code, fmt = {"u8": (0x01, "<B"), "u32": (0x04, "<I"), "i32": (0x14, "<i")}[typ]
            entries.append(entry(idx, code, 1, 0xFF, key, struct.pack(fmt, val).ljust(8, b"\xff")))
        elif typ in ("string", "blob"):
            payload = (val.encode() + b"\x00") if typ == "string" else bytes(val)
            span = 1 + (len(payload) + 31) // 32
            code = 0x21 if typ == "string" else 0x42
            chunk = 0xFF if typ == "string" else 0
            head = entry(idx, code, span, chunk, key, struct.pack("<HHI", len(payload), 0xFFFF, _crc(payload)))
            body = payload.ljust((span - 1) * 32, b"\xff")
            entries.append(head + body)
            if typ == "blob":
                entries.append(entry(idx, 0x48, 1, 0xFF, key, struct.pack("<IBB", len(payload), 1, 0) + b"\xff\xff"))
    page = bytearray(b"\xff" * 4096)
    hdr = struct.pack("<II", 0xFFFFFFFE, 0) + bytes([0xFE]) + b"\xff" * 19
    page[0:28] = hdr
    page[28:32] = struct.pack("<I", _crc(hdr[4:28]))
    bitmap = bytearray(b"\xff" * 32)
    slot = 0
    for blob in entries:
        n = len(blob) // 32
        page[64 + slot * 32 : 64 + (slot + n) * 32] = blob
        for k in range(slot, slot + n):
            bitmap[k // 4] &= ~(0b01 << ((k % 4) * 2)) & 0xFF  # 11 -> 10 (écrit)
        slot += n
    page[32:64] = bitmap
    return bytes(page).ljust(size, b"\xff")


def otadata(seq: int = 1) -> bytes:
    rec = struct.pack("<I20sI", seq, b"\xff" * 20, 2)
    rec += struct.pack("<I", zlib.crc32(struct.pack("<I", seq), 0xFFFFFFFF) & 0xFFFFFFFF)
    return (rec.ljust(0x1000, b"\xff") + b"\xff" * 0x1000)


def synthetic_flash(size: int = 16 * MB, encrypted: bool = False) -> bytes:
    img = bytearray(b"\xff" * size)

    def put(off, data):
        img[off : off + len(data)] = data

    if encrypted:
        rnd = hashlib.sha256(b"seed").digest()
        stream = (rnd * (size // 32 + 1))[:size]
        return bytes(stream)
    put(0x2000, bootloader_image())
    put(0x8000, partition_table())
    put(0x9000, nvs_partition([
        ("display", "vcom_mv", "i32", -1380),
        ("screen", "black_depth", "u8", 1),
        ("wifi", "ssid", "string", "ReseauSimule"),
        ("wifi", "password", "string", "secret-simule"),
        ("board", "uuid", "string", "00000000-1111-2222-3333-444444444444"),
        ("ui", "language", "u8", 2),
        ("factory_test", "blob_test", "blob", b"\x01\x02\x03\x04" * 10),
    ]))
    put(0xD000, otadata(1))
    put(0xF000, b"PHYSIM" + b"\x00" * 120)
    hints = b"\x00E0470A14-AF\x00TPS65185\x00FT6336U\x00BQ27220\x00PCF8563\x00SC7A20H\x00AT+GVER=1\x00metalio-e-ink4-plus\x00"
    put(0x80000, app_image(extra=hints))
    put(0x10000, b"SPIFFS-SIM" * 100)
    put(0xA80000, b"RES-SIM" * 100)
    put(0xAE4000, b"FONT-SIM" * 1000)
    return bytes(img)


# --- Faux port série ----------------------------------------------------------

def _slip(packet: bytes) -> bytes:
    return b"\xc0" + packet.replace(b"\xdb", b"\xdb\xdd").replace(b"\xc0", b"\xdb\xdc") + b"\xc0"


class FakeS31Port:
    """Émule le chargeur ROM puis le stub d'une ESP32-S31 derrière un port série.

    Options d'erreurs pour les tests : ``silent`` (ne répond pas), ``chip_id`` (autre
    puce), ``secure_download``, ``fail_read_at`` (déconnexion pendant la lecture),
    ``corrupt_second_read`` (une lecture diffère), ``flash_crypt_cnt``, ``secure_boot``.
    """

    def __init__(self, flash: bytes | None = None, *, silent=False, chip_id=32, secure_download=False,
                 fail_read_at: int | None = None, corrupt_second_read=False, flash_crypt_cnt=0,
                 secure_boot=False, jedec=0x1840C8, stub_fails=False):
        from espefuse.efuse.esp32s31.emulate_efuse_controller import EmulateEfuseController

        self.flash = bytearray(flash if flash is not None else synthetic_flash())
        self.silent = silent
        self.chip_id = chip_id
        self.secure_download = secure_download
        self.fail_read_at = fail_read_at
        self.corrupt_second_read = corrupt_second_read
        self.flash_crypt_cnt = flash_crypt_cnt
        self.secure_boot = secure_boot
        self.jedec = jedec
        self.stub_fails = stub_fails
        self.efuse = EmulateEfuseController(None, debug=False)
        self.efuse.set_major_chip_version(0) if hasattr(self.efuse, "set_major_chip_version") else None
        self._out = bytearray()
        self._in = bytearray()
        self.port = "simulation-metalio-4plus"
        self.name = self.port
        self.timeout = 1
        self.write_timeout = None
        self.baudrate = 115200
        self.dtr = False
        self.rts = False
        self.is_open = True
        self.stub = False
        self.spi = {}
        self.read_count = 0
        self.zero_reads = 0
        self.received_ops: list[int] = []
        self.flash_writes = 0

    # API pyserial minimale utilisée par esptool
    def inWaiting(self):
        return len(self._out)

    in_waiting = property(inWaiting)

    def read(self, n=1):
        n = max(1, n)
        data = bytes(self._out[:n])
        del self._out[:n]
        return data

    def write(self, data):
        self._in += data
        self._process()
        return len(data)

    def flushInput(self):
        pass

    reset_input_buffer = flushInput

    def flushOutput(self):
        pass

    reset_output_buffer = flushOutput

    def setDTR(self, v):
        self.dtr = v

    def setRTS(self, v):
        self.rts = v

    def close(self):
        self.is_open = False

    def isOpen(self):
        return self.is_open

    def open(self):
        self.is_open = True

    def fileno(self):
        raise OSError("pas de descripteur pour le port simulé")

    # Protocole
    def _process(self):
        while True:
            start = self._in.find(b"\xc0")
            if start < 0:
                self._in.clear()
                return
            end = self._in.find(b"\xc0", start + 1)
            if end < 0:
                return
            raw = bytes(self._in[start + 1 : end])
            del self._in[: end + 1]
            if not raw:
                continue
            pkt = raw.replace(b"\xdb\xdc", b"\xc0").replace(b"\xdb\xdd", b"\xdb")
            self._handle(pkt)

    def _reply(self, op, val=0, data=b"", status=b"\x00\x00"):
        body = data + status
        self._out += _slip(struct.pack("<BBHI", 1, op, len(body), val) + body)

    def _handle(self, pkt):
        if self.silent:
            return
        if len(pkt) == 4:  # accusé de lecture
            return
        _d, op, _l, _c = struct.unpack("<BBHI", pkt[:8])
        data = pkt[8:]
        self.received_ops.append(op)
        if op == 0x08:  # SYNC
            for _ in range(8):
                self._reply(op, 0 if self.stub else 0x20120707)
        elif op == 0x14:  # GET_SECURITY_INFO
            flags = (1 if self.secure_boot else 0) | (4 if self.secure_download else 0)
            payload = struct.pack("<IB7sII", flags, self.flash_crypt_cnt, b"\x00" * 7, self.chip_id, 0)
            self._reply(op, 0, payload)
        elif op == 0x0A:  # READ_REG
            (addr,) = struct.unpack("<I", data[:4])
            self._reply(op, self._read_reg(addr))
        elif op == 0x09:  # WRITE_REG
            for i in range(0, len(data), 16):
                addr, value, mask, _dl = struct.unpack("<IIII", data[i : i + 16])
                self._write_reg(addr, value, mask)
            self._reply(op)
        elif op in (0x05, 0x07):
            self._reply(op)
        elif op == 0x06:  # MEM_END
            self._reply(op)
            _flag, entry = struct.unpack("<II", data[:8])
            if entry and not self.stub_fails:
                self.stub = True
                self._out += _slip(b"OHAI")
        elif op in (0x0B, 0x0D, 0x0F):
            self._reply(op)
        elif op == 0xD2:  # READ_FLASH (stub)
            if self.secure_download:
                self._reply(op, 0, b"", b"\x01\x05")
                return
            offset, length, sector, _pk = struct.unpack("<IIII", data[:16])
            self.read_count += 1
            if self.fail_read_at is not None and self.read_count > self.fail_read_at:
                self.silent = True  # câble débranché : plus aucune réponse
                return
            chunk = bytes(self.flash[offset : offset + length])
            if offset == 0:
                self.zero_reads += 1
                if self.corrupt_second_read and self.zero_reads == 2:
                    chunk = bytes([chunk[0] ^ 0xFF]) + chunk[1:]
            self._reply(op)
            for i in range(0, len(chunk), sector):
                self._out += _slip(chunk[i : i + sector])
            self._out += _slip(hashlib.md5(chunk).digest())
        elif op == 0x13:  # SPI_FLASH_MD5
            addr, size, _a, _b = struct.unpack("<IIII", data[:16])
            digest = hashlib.md5(bytes(self.flash[addr : addr + size])).digest()
            self._reply(op, 0, digest if self.stub else digest.hex().encode())
        elif op in (0x02, 0x03, 0x04, 0x10, 0x11, 0x12, 0xD0, 0xD1, 0xD4):
            self.flash_writes += 1  # ne doit jamais arriver : la garde bloque avant
            self._reply(op)
        else:
            self._reply(op, 0, b"", b"\x01\x05")

    def _read_reg(self, addr):
        base = 0x20715000
        if base <= addr < base + 0x1000:
            return self.efuse.read_reg(addr)
        if addr == 0x20501000:  # SPI_CMD : la commande est déjà terminée
            return 0
        if addr == 0x20501000 + 0x58:
            return self.spi.get("result", 0)
        return self.spi.get(addr, 0)

    def _write_reg(self, addr, value, mask):
        if 0x20715000 <= addr < 0x20716000:
            self.flash_writes += 1
            return
        self.spi[addr] = value
        if addr == 0x20501000 and value & (1 << 18):
            cmd = self.spi.get(0x20501020, 0) & 0xFF
            if cmd == 0x9F:
                self.spi["result"] = self.jedec
            elif cmd in (0x05, 0x35, 0x15):
                self.spi["result"] = 0
            elif cmd == 0x5A:
                sfdp = b"SFDP\x06\x01\x01\xff" + b"\x00\x06\x01\x10\x30\x00\x00\xff" + b"\xff" * 48
                a = self.spi.get(0x20501004, 0) & 0xFFFFFF
                self.spi["result"] = struct.unpack("<I", sfdp[a : a + 4].ljust(4, b"\xff"))[0]
            else:
                self.spi["result"] = 0


class FakeFirmwareSerial:
    """Port série du firmware constructeur simulé : journal de démarrage et service @VCOM."""

    DEFAULT_LOG = (
        b"ESP-ROM:esp32s31-sim\r\nI (30) boot: chip revision: v0.0\r\n"
        b"I (40) boot.esp32s31: SPI Flash Size : 16MB\r\n"
        b"I (300) epd: display vcom=-1380 mV\r\n"
    )

    def __init__(self, log: bytes | None = None, answer_vcom: bool = True):
        self.buf = bytearray(self.DEFAULT_LOG if log is None else log)
        self.answer_vcom = answer_vcom
        self.written: list[bytes] = []

    @property
    def in_waiting(self):
        return len(self.buf)

    def read(self, n):
        d = bytes(self.buf[:n])
        del self.buf[:n]
        return d

    def write(self, data):
        import json

        self.written.append(bytes(data))
        if not self.answer_vcom:
            return
        req = json.loads(data.decode()[6:])
        self.buf += (b'\r\n@VCOM {"id":%d,"ok":true,"code":"OK","stage":"done","vcom_mv":-1380,"applied_mv":-1380,'
                     b'"panel_id":"E0470A14-AF_SIMULATION","local_saved":true,"board_model":"metalio-e-ink4-plus",'
                     b'"device_mac":"00:11:22:33:44:55"}\r\n' % req["id"])

    def close(self):
        pass
