"""Firmware size check: the OTA reserve is enforced on the A4 release build (Newt audit n° 1).

Calls the real post-build hook with the repository's partition table and platformio.ini,
on sparse files of the sizes to check. Run with the Python that has PlatformIO installed.
"""
import contextlib
import io
import os
from pathlib import Path
import runpy
import tempfile
import unittest

from platformio.project.config import ProjectConfig

ROOT = Path(__file__).resolve().parents[1]
CHECK = runpy.run_path(str(ROOT / 'scripts/check_firmware_size.py'))
SLOT = 0x640000  # partitions.csv app0/app1


class Exited(Exception):
    pass


class FakeEnv(dict):
    def __init__(self, config, name):
        super().__init__(PROJECT_DIR=str(ROOT), PIOENV=name)
        self.config = config

    def GetProjectOption(self, name):
        return self.config.get('env:' + self['PIOENV'], name)

    def Exit(self, code):
        raise Exited(code)


class FirmwareSizeCheckTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.config = ProjectConfig(str(ROOT / 'platformio.ini'), parse_extra=False)
        cls.tmp = tempfile.TemporaryDirectory()

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def image(self, size):
        path = os.path.join(self.tmp.name, f'firmware-{size}.bin')
        with open(path, 'wb') as fp:
            fp.truncate(size)
        return path

    def run_hook(self, environment, size):
        env = FakeEnv(self.config, environment)
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            try:
                CHECK['check_firmware_size'](None, [self.image(size)], env)
            except Exited:
                return False, out.getvalue() + err.getvalue()
        return True, out.getvalue() + err.getvalue()

    def test_release_target_keeps_the_reserve(self):
        self.assertEqual(self.config.get('env:eego_a4', 'custom_firmware_min_ota_reserve'), '300000')
        self.assertEqual(self.config.get('env:eego_a4', 'custom_firmware_ota_reserve_policy'), 'fail')
        cases = {
            5_706_096: True,   # published 2.1.0-beta.5
            6_253_600: True,   # exactly the reserve left
            6_253_601: False,  # one byte inside the reserve
            6_553_600: False,  # fills the slot
            6_553_601: False,  # over the slot
        }
        for size, expected in cases.items():
            with self.subTest(size=size):
                accepted, report = self.run_hook('eego_a4', size)
                self.assertEqual(accepted, expected, report)
                self.assertIn(f'Slot limit   {SLOT} bytes', report)
                self.assertIn(f'Image size   {size} bytes', report)
                self.assertIn(f'Margin       {SLOT - size} bytes', report)
                if size <= SLOT:
                    self.assertIn(f'gap {SLOT - size - 300000:+d} bytes', report)

    def test_other_builds_warn_inside_the_reserve(self):
        for environment in ('eego_a4-debug', 'metalio_eink4plus'):
            with self.subTest(environment=environment):
                self.assertEqual(self.config.get('env:' + environment, 'custom_firmware_ota_reserve_policy'), 'warn')
                accepted, report = self.run_hook(environment, 6_253_601)
                self.assertTrue(accepted, report)
                self.assertIn('Warning: 1 bytes inside the OTA reserve', report)
                accepted, report = self.run_hook(environment, 6_553_601)
                self.assertFalse(accepted, report)

    def test_unknown_policy_is_refused(self):
        with self.assertRaises(ValueError):
            CHECK['evaluate'](1, 2, 1, 'ignore')

    def test_command_line_checks_the_published_file(self):
        partitions = str(ROOT / 'partitions.csv')
        quiet = io.StringIO()
        with contextlib.redirect_stdout(quiet), contextlib.redirect_stderr(quiet):
            self.assertEqual(CHECK['main']([self.image(6_253_600), '--partitions', partitions, '--min-reserve', '300000']), 0)
            self.assertEqual(CHECK['main']([self.image(6_253_601), '--partitions', partitions, '--min-reserve', '300000']), 1)
            self.assertEqual(CHECK['main']([self.image(6_553_601), '--partitions', partitions]), 1)
            # What release.yml runs on the file it publishes.
            self.assertEqual(CHECK['main']([self.image(5_706_096), '--pio-env', 'eego_a4']), 0)
            self.assertEqual(CHECK['main']([self.image(6_253_601), '--pio-env', 'eego_a4']), 1)
            self.assertEqual(CHECK['main']([self.image(6_253_601), '--pio-env', 'eego_a4-debug']), 0)


if __name__ == '__main__':
    unittest.main()
