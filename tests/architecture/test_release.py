"""Negative tests for source, service, package content and client export drift."""
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2]/'tools'))
import release


class Release(unittest.TestCase):
    def setUp(self):
        files = tempfile.TemporaryDirectory()
        self.addCleanup(files.cleanup)
        self.root = Path(files.name)
        self.target = self.root/'package'
        self.bin = self.root/'win'
        self.identity = {'source':'f'*64, 'revision':'a'*40, 'sourceFiles':2}
        self.versions = {'protocol':3, 'rosterVersion':'b'*64, 'catalogueVersion':'c'*64}
        for folder in (self.root/'content', self.target):
            (folder/'scripts').mkdir(parents=True)
            (folder/'config').mkdir()
            (folder/'scripts/hit.lua').write_bytes(b'original script')
            (folder/'config/cards.json').write_bytes(b'[]')
        self.bin.mkdir()
        for name in release.SERVICES:
            for folder in (self.bin,self.target):
                (folder/name).write_bytes(name.encode())
        (self.target/release.DATA).mkdir()
        for name in (*release.CLIENT, release.DATA+'/hearthstonelike.dll'):
            (self.target/name).write_bytes(name.encode())
        for guard in (patch.object(release,'ROOT',self.root),
                      patch.object(release,'source',return_value=self.identity),
                      patch.object(release,'public_versions',return_value=self.versions)):
            guard.start()
            self.addCleanup(guard.stop)
        release.write(self.bin/'build-stamp.json', {
            **self.identity, 'versions':self.versions,
            'services':release.hashes(self.bin,release.SERVICES),
            'runtime':release.runtime(self.root/'content')})
        self.invoke('export')

    def invoke(self, action, *args):
        argv = ['release.py', action, '--expect', 'f'*64, '--bin', str(self.bin),
                '--game',str(self.target),'--dest',str(self.target),*args]
        with patch.object(sys,'argv',argv), patch('builtins.print'):
            release.main()

    def test_verified_local_and_independent_online(self):
        self.invoke('package')
        manifest = self.target/'release.json'
        self.assertEqual(release.read(manifest)['mode'], 'local')
        self.assertIn('ember_sim.exe', release.read(manifest)['services'])
        (self.bin/'build-stamp.json').unlink()
        (self.target/'Emberfall.exe').write_bytes(b'online desktop')
        self.invoke('package','--online')
        data = json.loads(manifest.read_text('utf-8'))
        self.assertEqual(data['mode'], 'online')
        self.assertEqual(list(data['client']), ['Emberfall.exe'])
        self.assertNotIn('services', data)

    def test_binary_client_and_content_replacements_fail_closed(self):
        for path in [self.bin/'ember_server.exe', self.target/'ember_player.exe',
                     self.bin/'ember_sim.exe', self.root/'content/scripts/hit.lua',
                     self.target/'config/cards.json', self.target/release.DATA/'hearthstonelike.dll',
                     self.target/'hearthstonelike.pck']:
            with self.subTest(file=path.name):
                original = path.read_bytes()
                path.write_bytes(b'old build')
                with self.assertRaisesRegex(ValueError,'differs from'):
                    self.invoke('package')
                path.write_bytes(original)
        (self.target/'scripts/unlisted.lua').write_bytes(b'extra')
        with self.assertRaisesRegex(ValueError,'unlisted.lua'):
            self.invoke('package')

    def test_changed_checkout_and_contract(self):
        with patch.object(release,'source',return_value={**self.identity,'source':'9'*64}):
            with self.assertRaisesRegex(ValueError,'source changed'):
                self.invoke('package')
        with patch.object(release,'public_versions',return_value={**self.versions,'protocol':100}):
            with self.assertRaisesRegex(ValueError,'protocol'):
                self.invoke('check')


if __name__ == '__main__':
    unittest.main()
