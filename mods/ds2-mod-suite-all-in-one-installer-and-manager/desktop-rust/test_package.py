import hashlib
import json
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest.mock import patch

from package import write_variant


class CatalogProtectionTests(unittest.TestCase):
    def test_suite_builds_keep_control_flow_guard(self):
        catalog = json.loads(Path(__file__).with_name('catalog.json').read_text(encoding='utf-8'))
        guarded = {f['target'] for mod in catalog['mods'] for f in mod['files']
                   if f.get('requireControlFlowGuard')}
        self.assertLessEqual({'ds2_chiral_bandwidth_costs.asi', 'ds2_lost_cargo_likes_booster.asi'}, guarded)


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
        manager.write_bytes(b'manager')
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
