import hashlib
import json
from pathlib import Path
import shutil
import tempfile
import unittest
from flasher.core import install, installation_arguments, load_bundle

ROOT = Path(__file__).resolve().parents[1]


class InstallerTests(unittest.TestCase):
    def test_complete_factory_layout_and_usb_profile(self):
        bundle = load_bundle(ROOT, "stable")
        for channel in ('stable',):
            factory = (ROOT / f'firmware/{channel}/factory.bin').read_bytes()
            for offset, name in [(0, 'bootloader.bin'), (0x8000, 'partitions.bin'), (0xf000, 'ota_data_initial.bin'), (0x20000, 'firmware.bin')]:
                content = (ROOT / f'firmware/{channel}/{name}').read_bytes()
                self.assertEqual(factory[offset:offset+len(content)], content)
            # Never include a device's provisioned NVS or data dump.
            self.assertEqual(factory[0x9000:0xf000], bytes([255]) * 0x6000)

    @unittest.skipIf(__import__('sys').platform == 'win32', 'Symlink privileges vary on Windows')
    def test_macos_bundle_resource_symlink_is_supported(self):
        with tempfile.TemporaryDirectory() as temp:
            base = Path(temp)
            resources = base / 'Resources'
            frameworks = base / 'Frameworks'
            resources.mkdir(); frameworks.mkdir()
            shutil.copytree(ROOT / 'firmware', resources / 'firmware')
            (frameworks / 'firmware').symlink_to('../Resources/firmware', target_is_directory=True)
            self.assertEqual(load_bundle(frameworks, 'stable')['version'], load_bundle(ROOT, 'stable')['version'])

    def test_explicit_erasure_consent_and_no_shell_command(self):
        with self.assertRaises(ValueError):
            installation_arguments(ROOT, 'stable', 'COM4', erase_confirmed=False)
        for port in ('', '-x', 'bad\x00port'):
            with self.assertRaises(ValueError):
                installation_arguments(ROOT, 'stable', port, erase_confirmed=True)
        probe, write = installation_arguments(ROOT, 'stable', '/dev/cu.usbmodem101', erase_confirmed=True)
        self.assertIn('flash-id', probe)
        self.assertIn('--erase-all', write)
        self.assertIn('esp32s3', write)
        self.assertEqual(write[-2], '0x0')

    def test_wrong_flash_size_never_writes(self):
        commands = []
        def fake(args):
            commands.append(args)
            print('Detected flash size: 4MB')
        with self.assertRaises(ValueError):
            install(ROOT, 'stable', 'COM4', erase_confirmed=True, emit=lambda s: None, esptool_main=fake)
        self.assertEqual(len(commands), 1)
        self.assertNotIn('--erase-all', commands[0])

    def test_probe_failure_never_writes(self):
        commands = []
        def fake(args):
            commands.append(args)
            raise RuntimeError('wrong chip or no USB')
        with self.assertRaises(RuntimeError):
            install(ROOT, 'stable', 'COM4', erase_confirmed=True, emit=lambda s: None, esptool_main=fake)
        self.assertEqual(len(commands), 1)

    def test_correct_probe_then_install_only_after_validation(self):
        commands = []
        def fake(args):
            commands.append(args)
            if 'flash-id' in args:
                print('Detected flash size: 16MB')
        install(ROOT, 'stable', 'COM4', erase_confirmed=True, emit=lambda s: None, esptool_main=fake)
        self.assertEqual(len(commands), 2)
        self.assertIn('write-flash', commands[1])

    def test_tampering_blocks_all_serial_operations(self):
        with tempfile.TemporaryDirectory() as temp:
            copy = Path(temp)
            shutil.copytree(ROOT / 'firmware', copy / 'firmware')
            image = copy / 'firmware/stable/factory.bin'
            image.write_bytes(b'changed')
            with self.assertRaises(ValueError):
                installation_arguments(copy, 'stable', 'COM4', erase_confirmed=True)

    def test_catalog_path_traversal_is_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            copy = Path(temp)
            shutil.copytree(ROOT / 'firmware', copy / 'firmware')
            catalog = copy / 'firmware/catalog.json'
            data = json.loads(catalog.read_text())
            data['channels']['stable']['files'][0]['path'] = '../outside'
            catalog.write_text(json.dumps(data))
            with self.assertRaises(ValueError):
                load_bundle(copy, 'stable')

