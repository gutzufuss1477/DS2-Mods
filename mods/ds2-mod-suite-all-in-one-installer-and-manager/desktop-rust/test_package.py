import configparser
import hashlib
import json
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest.mock import patch

from package import main as package_main, write_variant
from prepare import verify_debug_log_default, verify_debug_log_fields
from stage_release import main as stage_release


def pe_fixture(dll=False):
    header = bytearray(256)
    header[:2] = b'MZ'
    header[0x3c:0x40] = (128).to_bytes(4, 'little')
    header[128:132] = b'PE\0\0'
    header[132:134] = (0x8664).to_bytes(2, 'little')
    header[150:152] = (0x2002 if dll else 0x0002).to_bytes(2, 'little')
    header[152:154] = (0x20b).to_bytes(2, 'little')
    return header


class CatalogProtectionTests(unittest.TestCase):
    def test_shipped_debug_log_setting_is_opt_in(self):
        verify_debug_log_default('[Mod]\n;DebugLog=1\nDebugLog=0 ; optional', 'example.ini')
        with self.assertRaisesRegex(ValueError, 'DebugLog must default to off'):
            verify_debug_log_default('[Mod]\n DebugLog = 1', 'example.ini')

    def test_manager_settings_cannot_override_opt_in_default(self):
        field = {'key': 'DebugLog', 'id': 'test-log', 'type': 'bool', 'defaultValue': '0'}
        verify_debug_log_fields([field])
        for override in ({'defaultValue': '1'}, {'type': 'int'}):
            with self.assertRaisesRegex(ValueError, 'Manager DebugLog must default to off'):
                verify_debug_log_fields([{**field, **override}])

    def test_remote_v4_staging_checks_original_archive(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            archive = root / 'remote-v4.zip'
            with zipfile.ZipFile(archive, 'w') as z:
                z.writestr('DS2_Remote_Orders_Overlay.ini', '[Overlay]\nScale=auto')
            out = root / 'staging'
            args = ['stage_release.py', '--remote-archive', str(archive),
                    '--baseline', str(root), '--out', str(out)]
            with patch('sys.argv', args), self.assertRaisesRegex(ValueError, 'archive hash mismatch: remote-orders-scaled'):
                stage_release()
            self.assertFalse(out.exists())

    def test_suite_builds_keep_control_flow_guard(self):
        catalog = json.loads(Path(__file__).with_name('catalog.json').read_text(encoding='utf-8'))
        guarded = {mod['id'] for mod in catalog['mods'] for f in mod['files']
                   if f['kind'] == 'binary' and f.get('requireControlFlowGuard')}
        # These retained variants had guard instrumentation and a target table in 1.17.1.
        previous = {
            'apas-memory-costs', 'beach-jump-with-cargo', 'chiral-bandwidth-costs',
            'coffin-board-all-terrain-speed', 'construction-anywhere', 'construction-max-level-on-build',
            'extended-bt-cord-cutting-range', 'floating-carrier-cargo-capacity', 'high-density-backpack-classic',
            'high-density-backpack-modules', 'hill-assist-and-speed-boost', 'improved-odradek-scan',
            'infrastructure-one-unit', 'jump-ramp-unlimited', 'lost-cargo-likes-booster',
            'pickup-cargo-capacity', 'porter-grade-booster', 'proficiency-bonus-multiplier',
            'remote-orders-overlay', 'sam-overhaul', 'sam-stats-booster', 'tri-cruiser-cargo-capacity',
            'weapons-anywhere', 'zipline-range',
        }
        self.assertLessEqual(previous, guarded)


class PackageIntegrityTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = Path(temp.name)
        self.out = root / 'packages'
        self.out.mkdir()
        self.source = root / 'settings.ini'
        self.source.write_bytes(b'settings')
        self.name = 'payload/settings.ini'
        self.expected = {self.name: hashlib.sha256(b'settings').hexdigest()}
        manager = root / 'manager.fixture'
        manager.write_bytes(pe_fixture())
        self.files = {'DS2ModManager.exe': manager, self.name: self.source}

    def build(self):
        return write_variant(self.out, 'complete', 'test', self.files, self.expected)

    def test_archive_matches_catalog_and_manifest(self):
        result = self.build()
        with zipfile.ZipFile(result['archive']) as archive:
            meta = json.loads(archive.read('DS2-Mod-Suite/manifest.json'))
            self.assertEqual(meta['files'][self.name]['sha256'], self.expected[self.name])
            for name, record in meta['files'].items():
                data = archive.read('DS2-Mod-Suite/' + name)
                self.assertEqual(record, {'bytes': len(data), 'sha256': hashlib.sha256(data).hexdigest()})
            self.assertEqual(meta['files']['DS2ModManager.exe']['sha256'], result['exe_sha256'])
            self.assertEqual(result['native_files'], {'DS2ModManager.exe': result['exe_sha256']})

    def test_complete_test_zip_contains_optional_logging_example(self):
        repo = self.out.parent / 'repo'
        manager = repo / 'mods' / 'suite' / 'desktop-rust'
        generated = manager / 'src-tauri' / 'generated'
        generated.mkdir(parents=True)
        (manager / 'README.md').write_text('Test suite', encoding='utf-8')
        (manager / 'package.json').write_text('{"version":"test"}', encoding='utf-8')
        (manager / 'build-dependencies.json').write_text('{"packages":[]}', encoding='utf-8')
        path = Path('validation/mod-logging/DS2ModDiagnostics.ini')
        example = (Path(__file__).resolve().parents[3] / path).read_bytes()
        (repo / path.parent).mkdir(parents=True)
        (repo / path).write_bytes(example)
        payload = repo / 'input'
        payload.mkdir()
        loader = pe_fixture(dll=True)
        (payload / 'loader.dll').write_bytes(loader)
        catalog = {'loader': {'payload': 'loader.dll', 'sha256': hashlib.sha256(loader).hexdigest()},
                   'mods': []}
        (generated / 'data.json').write_text(json.dumps({'catalog': catalog}), encoding='utf-8')
        args = ['package.py', '--payload-root', str(payload), '--out', str(self.out),
                '--exe', str(self.files['DS2ModManager.exe'])]
        with patch('package.__file__', str(manager / 'package.py')), patch('sys.argv', args), patch('builtins.print'):
            package_main()
        archive, = self.out.glob('*.zip')
        with zipfile.ZipFile(archive) as z:
            member = 'DS2-Mod-Suite/examples/DS2ModDiagnostics.ini'
            self.assertEqual(z.read(member), example)
            config = configparser.ConfigParser()
            config.read_string(z.read(member).decode('utf-8-sig'))
            for section in ('CraftingUnlocks', 'HighDensityBackpack'):
                self.assertFalse(config.getboolean(section, 'DebugLog'))
            self.assertNotIn('DS2-Mod-Suite/DS2ModDiagnostics.ini', z.namelist())

    def test_executable_in_license_input_is_rejected(self):
        self.files['licenses/native/LICENSE.txt'] = self.files['DS2ModManager.exe']
        with self.assertRaisesRegex(ValueError, 'Unlisted native file'):
            self.build()
        self.assertEqual(list(self.out.iterdir()), [])

    def test_catalog_plugin_must_be_a_dll(self):
        name = 'payload/mods/example/example.asi'
        plugin = self.out.parent / 'plugin.fixture'
        self.files[name] = plugin
        for dll in (False, True):
            raw = pe_fixture(dll)
            plugin.write_bytes(raw)
            self.expected[name] = hashlib.sha256(raw).hexdigest()
            if dll:
                self.assertEqual(self.build()['native_files'][name], self.expected[name])
            else:
                with self.assertRaisesRegex(ValueError, 'Unexpected executable/DLL type'):
                    self.build()

    def test_wrong_source_is_rejected_before_publication(self):
        self.source.write_bytes(b'different settings')
        with self.assertRaisesRegex(ValueError, 'Catalog hash mismatch'):
            self.build()
        self.assertEqual(list(self.out.iterdir()), [])

    def test_wrong_archived_bytes_are_rejected_before_publication(self):
        write = zipfile.ZipFile.write

        def changed_copy(archive, filename, arcname):
            if arcname == 'DS2-Mod-Suite/' + self.name:
                Path(filename).write_bytes(b'changed after staging')
            return write(archive, filename, arcname)

        with patch.object(zipfile.ZipFile, 'write', changed_copy):
            with self.assertRaisesRegex(ValueError, 'Archived file hash mismatch'):
                self.build()
        self.assertEqual(list(self.out.iterdir()), [])


if __name__ == '__main__':
    unittest.main()
