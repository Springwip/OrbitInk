"""Read-only A4 installation check (Newt audit n° 2): the two known tables and an unknown
one, the active slot from otadata, and the published beta.5 size (5,706,096 bytes)."""
import contextlib
import hashlib
import io
import os
from pathlib import Path
import runpy
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib

ROOT = Path(__file__).resolve().parents[1]
CHECK = runpy.run_path(str(ROOT / 'scripts/a4_install_check.py'))
BETA5 = 5_706_096


def entry(label, ptype, subtype, offset, size):
    return struct.pack('<2sBBII16sI', b'\xaa\x50', ptype, subtype, offset, size, label.encode(), 0)


def table(rows, md5=True):
    data = b''.join(entry(*row) for row in rows)
    if md5:
        data += b'\xeb\xeb' + b'\xff' * 14 + hashlib.md5(data).digest()
    return data + b'\xff' * (0xC00 - len(data))


def orbitink_table():
    # Read from partitions.csv itself, so the test follows the repository's table.
    rows = []
    kinds = {'app': 0, 'data': 1}
    subtypes = {'nvs': 2, 'ota': 0, 'ota_0': 0x10, 'ota_1': 0x11, 'spiffs': 0x82, 'coredump': 3}
    for line in (ROOT / 'partitions.csv').read_text().splitlines():
        cells = [c.strip() for c in line.split(',')]
        if not cells[0] or cells[0].startswith('#'):
            continue
        rows.append((cells[0], kinds[cells[1]], subtypes[cells[2]], int(cells[3], 0), int(cells[4], 0)))
    return table(rows)


FACTORY = table([
    ('nvs', 1, 2, 0x9000, 0x5000),
    ('otadata', 1, 0, 0xE000, 0x2000),
    ('app0', 0, 0x10, 0x10000, 0x500000),
    ('app1', 0, 0x11, 0x510000, 0x500000),
    ('fonts', 1, 0x40, 0xA10000, 0x4E0000),
    ('spiffs', 1, 0x82, 0xEF0000, 0x100000),
    ('coredump', 1, 3, 0xFF0000, 0x10000),
])
UNKNOWN = table([
    ('nvs', 1, 2, 0x9000, 0x5000),
    ('otadata', 1, 0, 0xE000, 0x2000),
    ('app0', 0, 0x10, 0x10000, 0x300000),
    ('app1', 0, 0x11, 0x310000, 0x300000),
])


def otadata(seq):
    record = struct.pack('<I', seq) + b'\xff' * 20 + struct.pack('<I', 2)
    record += struct.pack('<I', zlib.crc32(record[:4], 0xFFFFFFFF))
    return record + b'\xff' * (0x1000 - 32) + b'\xff' * 0x1000


class A4InstallCheckTest(unittest.TestCase):
    def test_orbitink_table_accepts_the_beta5_image(self):
        qualified, lines = CHECK['check'](orbitink_table(), otadata(1), BETA5)
        self.assertTrue(qualified, lines)
        self.assertIn('Partition table  orbitink', lines)
        self.assertIn('Active slot      app0', lines)
        self.assertIn('Update would write app1: 6553600 bytes', lines)

    def test_encoder_matches_esp_idf_when_available(self):
        # The table bytes this test builds equal ESP-IDF's own (gen_esp32part.py, in the
        # Arduino framework package once a build has run); skipped without it.
        tool = Path.home() / '.platformio/packages/framework-arduinoespressif32/tools/gen_esp32part.py'
        if not tool.exists():
            self.skipTest('gen_esp32part.py not installed')
        with tempfile.TemporaryDirectory() as tmp:
            out = os.path.join(tmp, 'partitions.bin')
            subprocess.run([sys.executable, str(tool), '-q', str(ROOT / 'partitions.csv'), out], check=True)
            with open(out, 'rb') as fp:
                self.assertEqual(fp.read(), orbitink_table())

    def test_active_slot_follows_the_newest_record(self):
        _, lines = CHECK['check'](orbitink_table(), otadata(2), BETA5)
        self.assertIn('Active slot      app1', lines)
        self.assertIn('Update would write app0: 6553600 bytes', lines)
        _, lines = CHECK['check'](orbitink_table(), b'\xff' * 0x2000, BETA5)
        self.assertIn('Active slot      first slot (no OTA record)', lines)

    def test_orbitink_table_refuses_an_image_over_the_slot(self):
        qualified, lines = CHECK['check'](orbitink_table(), otadata(1), 0x640001)
        self.assertFalse(qualified, lines)

    def test_factory_table_refuses_the_beta5_image(self):
        qualified, lines = CHECK['check'](FACTORY, otadata(1), BETA5)
        self.assertFalse(qualified, lines)
        self.assertIn('Partition table  eego-factory', lines)
        self.assertIn('Refused: factory table. The image is 463216 bytes over a 5 MiB slot.', lines)
        # Even an image that would fit: the path from the factory firmware is not qualified.
        qualified, _ = CHECK['check'](FACTORY, otadata(1), 4_000_000)
        self.assertFalse(qualified)

    def test_unknown_table_is_refused(self):
        qualified, lines = CHECK['check'](UNKNOWN, None, BETA5)
        self.assertFalse(qualified, lines)
        self.assertIn('Partition table  not recognised', lines)

    def test_damaged_table_cannot_be_checked(self):
        damaged = bytearray(orbitink_table())
        damaged[40] ^= 1
        with self.assertRaises(CHECK['ReadError']):
            CHECK['check'](bytes(damaged), None, BETA5)

    def test_command_line_exit_codes(self):
        with tempfile.TemporaryDirectory() as tmp:
            image = os.path.join(tmp, 'image.bin')
            with open(image, 'wb') as fp:
                fp.truncate(BETA5)
            paths = {}
            for name, data in (('orbitink', orbitink_table()), ('factory', FACTORY), ('unknown', UNKNOWN),
                               ('otadata', otadata(1)), ('garbage', b'\x00' * 64)):
                paths[name] = os.path.join(tmp, name + '.bin')
                with open(paths[name], 'wb') as fp:
                    fp.write(data)
            quiet = io.StringIO()
            with contextlib.redirect_stdout(quiet), contextlib.redirect_stderr(quiet):
                main = CHECK['main']
                self.assertEqual(main([image, '--table', paths['orbitink'], '--otadata', paths['otadata']]), 0)
                self.assertEqual(main([image, '--table', paths['factory']]), 1)
                self.assertEqual(main([image, '--table', paths['unknown']]), 1)
                self.assertEqual(main([image, '--table', paths['garbage']]), 2)


if __name__ == '__main__':
    unittest.main()
