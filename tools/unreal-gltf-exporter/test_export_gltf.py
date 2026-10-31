import json
from pathlib import Path
import tempfile
import unittest

from export_gltf import complete, export_one, folder_name, local_uri


class RecoveryTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.identity = {'key': '/Game/Chair.Chair', 'revision': '1'}

    def write(self, path):
        path.write_text(json.dumps({'asset': {'version': '2.0'},
                                   'buffers': [{'uri': 'mesh.bin', 'byteLength': 4}]}))
        path.with_name('mesh.bin').write_bytes(b'mesh')

    def test_completed_export_is_skipped(self):
        self.assertEqual(export_one(self.root, self.identity, self.write), 'exported')
        self.assertEqual(export_one(self.root, self.identity,
                                   lambda _: self.fail('Should skip')), 'skipped')

    def test_crash_retries_only_incomplete(self):
        def crash(path):
            path.write_text('{}')
            raise RuntimeError('simulated crash')
        with self.assertRaises(RuntimeError):
            export_one(self.root, self.identity, crash)
        self.assertFalse((self.root / folder_name(self.identity['key'])).exists())
        self.assertEqual(export_one(self.root, self.identity, self.write), 'exported')

    def test_corruption_and_revision_trigger_retry(self):
        export_one(self.root, self.identity, self.write)
        folder = self.root / folder_name(self.identity['key'])
        (folder / 'mesh.bin').write_bytes(b'bad!')
        self.assertFalse(complete(folder, self.identity))
        export_one(self.root, self.identity, self.write)
        changed = dict(self.identity, revision='2')
        self.assertFalse(complete(folder, changed))
        self.assertEqual(export_one(self.root, changed, self.write), 'exported')

    def test_missing_dependency_not_committed(self):
        def missing(path):
            self.write(path)
            path.with_name('mesh.bin').unlink()
        with self.assertRaises(ValueError):
            export_one(self.root, self.identity, missing)

    def test_uri_cannot_escape_folder(self):
        for uri in ('../outside.bin', '%2e%2e/outside.bin', 'https://example.com/a'):
            with self.assertRaises(ValueError):
                local_uri(self.root, uri)


if __name__ == '__main__':
    unittest.main()
