"""Verify A4 build capabilities, firmware naming and release catalog compatibility.

Run with the Python interpreter that has PlatformIO installed.
"""
import hashlib
import json
import os
import re
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from platformio.project.config import ProjectConfig

ROOT = Path(__file__).resolve().parents[1]
RENAME = runpy.run_path(str(ROOT / 'scripts/rename_firmware.py'))
VERSION = runpy.run_path(str(ROOT / 'scripts/git_branch.py'))


class ArtifactEnv(dict):
    def __init__(self, config, name):
        super().__init__(PROJECT_DIR=str(ROOT), PIOENV=name)
        self.config = config

    def GetProjectOption(self, name):
        return self.config.get('env:' + self['PIOENV'], name)


class EegoA4ReleaseTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.config = ProjectConfig(str(ROOT / 'platformio.ini'), parse_extra=False)

    def test_debug_and_production_capabilities(self):
        for name in ('eego_a4', 'eego_a4-debug'):
            with self.subTest(environment=name):
                section = 'env:' + name
                get = lambda key: self.config.get(section, key)
                self.assertEqual(get('board_build.mcu'), 'esp32s3')
                self.assertEqual(get('board_build.flash_mode'), 'dio')
                self.assertEqual(get('board_build.arduino.memory_type'), 'dio_opi')
                self.assertEqual(get('board_build.partitions'), 'partitions.csv')
                self.assertEqual(get('custom_firmware_device_type'), 'eego_a4')
                flags = get('build_flags')
                for define in ('FREEINK_DEVICE_EEGO_A4',
                               'FREEINK_FB_PSRAM', 'FREEINK_CAP_USB_MSC',
                               'ORBITINK_APP_CAP_USB_DRIVE', 'USE_BLOCK_DEVICE_INTERFACE',
                               'ARDUINO_USB_MODE'):
                    self.assertIn(f'-D{define}=1', flags)
                self.assertIn('-DBOARD_HAS_PSRAM', flags)
                self.assertEqual([f for f in flags if f.startswith('-DLOG_LEVEL=')],
                                 ['-DLOG_LEVEL=1'])
                self.assertFalse(any(f.startswith('-DORBITINK_VERSION=') for f in flags))
                self.assertEqual('-DCROSSPOINT_WAIT_FOR_USB_SERIAL' in flags, name.endswith('-debug'))

    def test_release_and_rc_versions(self):
        env = ArtifactEnv(self.config, 'eego_a4')
        with patch.dict(os.environ, {}, clear=True):
            development = VERSION['get_hardware_version'](str(ROOT), env['PIOENV'])
            # CrossPoint's development scheme: <version>-dev-<branch>-<commit>, then the device.
            self.assertRegex(development, r'^' + re.escape(VERSION['get_orbitink_version'](str(ROOT)))
                             + r'-dev-[A-Za-z0-9._-]+-[0-9a-f]{4,}-eego_a4$')
            self.assertNotIn('+', development)
            metalio = VERSION['get_hardware_version'](str(ROOT), 'metalio_eink4plus')
            self.assertTrue(metalio.endswith('-metalio_eink4plus'), metalio)
        with patch.dict(os.environ, {'ORBITINK_RELEASE_VERSION': '2.0.0'}, clear=True):
            self.assertEqual(VERSION['get_hardware_version'](str(ROOT), env['PIOENV']), '2.0.0-eego_a4')
        with patch.dict(os.environ, {'ORBITINK_RELEASE_VERSION': '1', 'ORBITINK_RC_HASH': 'abc1234'}, clear=True):
            expected = VERSION['get_orbitink_version'](str(ROOT)) + '-abc1234-RC'
            self.assertEqual(VERSION['get_hardware_version'](str(ROOT), env['PIOENV']), expected)

    def test_assets_and_catalog(self):
        with tempfile.TemporaryDirectory(prefix='orbitink-eego-assets-') as directory:
            root = Path(directory)
            # Exercise the real post-build hook for both environments.
            for name in ('eego_a4', 'eego_a4-debug'):
                env = ArtifactEnv(self.config, name)
                build = root / name
                build.mkdir()
                binary = build / 'firmware.bin'
                payload = b'app-CROSSPOINT-BOARD-V1:eego_a4;'
                binary.write_bytes(payload)
                for variables, expected in (
                    ({}, 'orbitink-eego_a4.bin'),
                    ({'ORBITINK_RELEASE_VERSION': '2.0.0'}, 'orbitink-eego_a4-v2.0.0.bin'),
                    ({'ORBITINK_RELEASE_VERSION': '1', 'ORBITINK_RC_BRANCH': '2.0.0',
                      'ORBITINK_RC_HASH': 'abc1234'}, 'orbitink-eego_a4-2.0.0-abc1234-RC.bin'),
                ):
                    with patch.dict(os.environ, variables, clear=True):
                        RENAME['rename_firmware'](None, [binary], env)
                    self.assertEqual((build / expected).read_bytes(), payload)
                stable = build / 'orbitink-eego_a4-v2.0.0.bin'
                output = build / 'catalog'
                subprocess.run([sys.executable, str(ROOT / 'scripts/generate_release_catalog.py'),
                                '--version', '2.0.0', '--repo', 'uxjulia/CrossInk',
                                '--firmware', str(stable), '--output', str(output)],
                               check=True, capture_output=True, text=True)
                release, = json.loads(output.read_text())['releases']
                self.assertEqual(release['variant'], 'eego_a4')
                self.assertEqual(release['supported_devices'], ['eego_a4'])
                self.assertEqual(release['size'], len(payload))
                self.assertEqual(release['firmware_sha256'], hashlib.sha256(payload).hexdigest())
                self.assertTrue(release['firmware_url'].endswith('/v2.0.0/' + stable.name))

    def test_workflows_build_and_publish_a4(self):
        ci = (ROOT / '.github/workflows/ci.yml').read_text()
        self.assertRegex(ci, r'environment: \[[^\n]*\beego_a4, eego_a4-debug\b[^\n]*\]')
        # Releases (alpha, beta, rc and final) are all built by release.yml from develop (or a
        # hotfix/X.Y.Z branch). This fork names release assets after ASSET_VERSION, the version with any
        # character outside [A-Za-z0-9._-] replaced by "-", and leaves out upstream's signed
        # release catalog, so each A4 file is listed once in the GitHub release files.
        workflows = ROOT / '.github/workflows'
        self.assertFalse((workflows / 'release_candidate.yml').exists())
        release = (workflows / 'release.yml').read_text()
        self.assertIn('- environment: eego_a4\n            firmware: orbitink-eego_a4', release)
        self.assertIn('ASSET: ${{ matrix.firmware }}-v${{ needs.prepare-release.outputs.asset_version }}',
                      release)
        base = 'release-firmware/orbitink-eego_a4-v${{ env.ASSET_VERSION }}'
        for suffix in ('.bin\n', '.bin.sha256\n', '-debug.zip\n'):
            self.assertEqual(release.count(base + suffix), 1, suffix)

if __name__ == '__main__':
    unittest.main()
