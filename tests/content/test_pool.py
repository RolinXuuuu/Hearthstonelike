import hashlib
import json
import unittest
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CARDS = json.loads((ROOT/'content/source/catalogue.json').read_text(encoding='utf-8'))['cards']


class PoolTests(unittest.TestCase):
    def test_identities_and_precedence(self):
        self.assertEqual(len(CARDS), 673)
        for key in ('id', 'key', 'name'):
            self.assertEqual(len({c[key] for c in CARDS}), 673)
        self.assertEqual(Counter(c['source']['pack'] for c in CARDS), {'core': 289, 'legacy': 384})
        overlaps = [c for c in CARDS if 'superseded' in c['source']]
        self.assertEqual(len(overlaps), 91)
        self.assertTrue(all(c['source']['pack'] == 'core' for c in overlaps))
        self.assertIn('火球术', {c['name'] for c in overlaps})
        self.assertTrue({'伊瑟拉', '沉睡者伊瑟拉'} <= {c['name'] for c in CARDS})

    def test_art_integrity(self):
        missing = []
        for card in CARDS:
            source = card['source']
            if 'error' in source:
                missing.append((card['name'], source['error']))
                continue
            data = (ROOT/'art/Cards'/f"{card['id']}.png").read_bytes()
            self.assertEqual(hashlib.sha256(data).hexdigest(), source['sha256'], card['name'])
        self.assertEqual(missing, [('纳特·帕格', 'html_instead_of_png')])

    def test_metadata(self):
        self.assertEqual(Counter(c['kind'] for c in CARDS),
                         {'unit': 401, 'spell': 248, 'weapon': 22, 'location': 1, 'hero': 1})
        self.assertEqual(len({key for c in CARDS for key in c['classes']}), 12)
        by_name = {c['name']: c for c in CARDS}
        self.assertEqual(by_name['熔核巨人']['cost'], 20)
        self.assertEqual(by_name['活力分流']['runes'], [1, 0, 0])
        self.assertEqual(by_name['纳特·帕格']['rarity'], 'LEGENDARY')
        self.assertTrue(all(c['cost'] >= 0 and sum(c['runes']) <= 3 for c in CARDS))


if __name__ == '__main__':
    unittest.main()
