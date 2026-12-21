#!/usr/bin/env python3
"""Read-only installation check for the EEGO Reader A4 (Newt audit n° 2).

Says, before anything is written, whether an OrbitInk image can be installed on a reader:
partition table recognised, active firmware slot, capacity of the slot an update would
write, and the size the image needs. It refuses every path that is not qualified.

From a reader connected by USB (download mode, read-only: two small reads, no write):

  python3 scripts/a4_install_check.py --port /dev/cu.usbmodem1101 orbitink-eego_a4-vX.bin

From files already read (tests, or a private backup):

  python3 scripts/a4_install_check.py --table table.bin [--otadata otadata.bin] image.bin

The reads cover the partition table (0x8000) and the OTA selector only. They hold no
personal data. A full flash backup does: never publish one (docs/installation.md).

Exit status: 0 = qualified path, 1 = refused, 2 = the reader or files could not be read.
"""

import argparse
import hashlib
import os
import struct
import subprocess
import sys
import tempfile
import zlib

TABLE_OFFSET = 0x8000
TABLE_LENGTH = 0xC00
ENTRY = struct.Struct('<2sBBII16sI')  # magic, type, subtype, offset, size, label, flags
ENTRY_MAGIC = b'\xaa\x50'  # bytes on flash, as gen_esp32part.py writes them
MD5_MAGIC = b'\xeb\xeb'
APP_TYPE = 0x00
DATA_TYPE = 0x01
OTA_DATA_SUBTYPE = 0x00
OTA_0 = 0x10
OTA_1 = 0x11
OTA_STATE_INVALID = 3
OTA_STATE_ABORTED = 4

# Known layouts, by their two OTA slots (offset, size) and what follows them.
ORBITINK = 'orbitink'
EEGO_FACTORY = 'eego-factory'
LAYOUTS = {
    # partitions.csv: OrbitInk, and the CrossPoint/CrossInk A4 builds it comes from.
    ORBITINK: ((0x10000, 0x640000), (0x650000, 0x640000)),
    # The factory table as Newt documents it (docs/A4_BUILD.md at cb9493be2): two 5 MiB
    # slots, then the factory fonts at 0xa10000, SPIFFS at 0xef0000.
    EEGO_FACTORY: ((0x10000, 0x500000), (0x510000, 0x500000)),
}
FACTORY_FONTS_OFFSET = 0xA10000


class ReadError(Exception):
    pass


def parse_table(data):
    """Return the entries of a binary ESP partition table as dicts. Raises ReadError when
    the bytes are not a table, or when its MD5 entry does not match."""
    entries = []
    for start in range(0, len(data) - ENTRY.size + 1, ENTRY.size):
        chunk = data[start:start + ENTRY.size]
        magic = chunk[:2]
        if magic == b'\xff\xff':
            break
        if magic == MD5_MAGIC:
            if chunk[16:32] != hashlib.md5(data[:start]).digest():
                raise ReadError('the partition table checksum (MD5) does not match')
            continue
        if magic != ENTRY_MAGIC:
            raise ReadError(f'no partition table entry at byte {start} (magic {magic.hex()})')
        _, ptype, subtype, offset, size, label, flags = ENTRY.unpack(chunk)
        entries.append({
            'type': ptype,
            'subtype': subtype,
            'offset': offset,
            'size': size,
            'label': label.split(b'\0', 1)[0].decode('ascii', 'replace'),
            'flags': flags,
        })
    if not entries:
        raise ReadError('the partition table is empty')
    return entries


def identify(entries):
    slots = tuple((e['offset'], e['size']) for e in sorted(
        (e for e in entries if e['type'] == APP_TYPE and e['subtype'] in (OTA_0, OTA_1)),
        key=lambda e: e['subtype']))
    for name, layout in LAYOUTS.items():
        if slots == layout:
            return name
    return None


def ota_slots(entries):
    return [e for e in sorted(entries, key=lambda e: e['subtype'])
            if e['type'] == APP_TYPE and e['subtype'] in (OTA_0, OTA_1)]


def active_slot_index(otadata):
    """Index (0 or 1) of the OTA slot the bootloader starts, from the otadata partition:
    the valid record with the highest sequence number. None when no record is valid
    (a fresh table boots the first slot)."""
    best = None
    for start in (0, 0x1000):
        record = otadata[start:start + 32]
        if len(record) < 32:
            continue
        seq, = struct.unpack_from('<I', record, 0)
        state, = struct.unpack_from('<I', record, 24)
        crc, = struct.unpack_from('<I', record, 28)
        if seq in (0, 0xFFFFFFFF) or state in (OTA_STATE_INVALID, OTA_STATE_ABORTED):
            continue
        # ESP-IDF: esp_rom_crc32_le(UINT32_MAX, &ota_seq, 4).
        if crc != zlib.crc32(record[0:4], 0xFFFFFFFF):
            continue
        if best is None or seq > best:
            best = seq
    if best is None:
        return None
    return (best - 1) % 2


def check(table_bytes, otadata_bytes, image_size):
    """Return (qualified, lines). Never writes anything."""
    entries = parse_table(table_bytes)
    layout = identify(entries)
    slots = ota_slots(entries)
    lines = []
    lines.append(f'Partition table  {layout or "not recognised"}')
    for e in slots:
        lines.append(f'  {e["label"]:<8} 0x{e["offset"]:06x}  {e["size"]} bytes')
    active = active_slot_index(otadata_bytes) if otadata_bytes else None
    if otadata_bytes is None:
        lines.append('Active slot      not read')
    elif active is None:
        lines.append('Active slot      first slot (no OTA record)')
    elif active < len(slots):
        lines.append(f'Active slot      {slots[active]["label"]}')
    destination = None
    if len(slots) == 2:
        destination = slots[1 if (active or 0) == 0 else 0]
        lines.append(f'Update would write {destination["label"]}: {destination["size"]} bytes')
    lines.append(f'Image needs      {image_size} bytes')

    if layout == ORBITINK:
        if destination and image_size <= destination['size']:
            lines.append('Qualified: install from the reader (SD card firmware update or Updates).')
            return True, lines
        lines.append('Refused: the image does not fit the slot an update would write.')
        return False, lines
    if layout == EEGO_FACTORY:
        over = image_size - destination['size']
        if over > 0:
            lines.append(f'Refused: factory table. The image is {over} bytes over a 5 MiB slot.')
        else:
            lines.append('Refused: factory table.')
        lines.append(f'  OrbitInk\'s larger slots would cover the factory fonts at 0x{FACTORY_FONTS_OFFSET:06x}.')
        lines.append('  No qualified path changes this table. Nothing was written.')
        return False, lines
    lines.append('Refused: unknown partition table. Nothing was written; do not flash.')
    return False, lines


def read_from_reader(port):
    """Read the table and the OTA selector with esptool (read_flash only)."""
    with tempfile.TemporaryDirectory() as tmp:
        table_path = os.path.join(tmp, 'table.bin')
        base = [sys.executable, '-m', 'esptool', '--chip', 'esp32s3', '--port', port]
        try:
            subprocess.run(base + ['read_flash', hex(TABLE_OFFSET), hex(TABLE_LENGTH), table_path],
                           check=True, stdout=subprocess.DEVNULL)
        except (OSError, subprocess.CalledProcessError) as error:
            raise ReadError(f'esptool could not read the partition table: {error}') from error
        with open(table_path, 'rb') as fp:
            table = fp.read()
        otadata = None
        selector = [e for e in parse_table(table) if e['type'] == DATA_TYPE and e['subtype'] == OTA_DATA_SUBTYPE]
        if selector:
            otadata_path = os.path.join(tmp, 'otadata.bin')
            try:
                subprocess.run(base + ['read_flash', hex(selector[0]['offset']), hex(selector[0]['size']), otadata_path],
                               check=True, stdout=subprocess.DEVNULL)
                with open(otadata_path, 'rb') as fp:
                    otadata = fp.read()
            except (OSError, subprocess.CalledProcessError):
                otadata = None
        return table, otadata


def main(argv=None):
    parser = argparse.ArgumentParser(description='Read-only EEGO A4 installation check.')
    parser.add_argument('image', help='OrbitInk image to install (.bin)')
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument('--port', help='serial port of the reader in download mode')
    source.add_argument('--table', help='partition table bytes read from 0x8000')
    parser.add_argument('--otadata', help='otadata partition bytes (with --table)')
    args = parser.parse_args(argv)

    try:
        image_size = os.path.getsize(args.image)
        if args.port:
            table, otadata = read_from_reader(args.port)
        else:
            with open(args.table, 'rb') as fp:
                table = fp.read()
            otadata = None
            if args.otadata:
                with open(args.otadata, 'rb') as fp:
                    otadata = fp.read()
        qualified, lines = check(table, otadata, image_size)
    except (OSError, ReadError) as error:
        print(f'Cannot check: {error}', file=sys.stderr)
        return 2
    for line in lines:
        print(line)
    return 0 if qualified else 1


if __name__ == '__main__':
    sys.exit(main())
