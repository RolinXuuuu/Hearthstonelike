from contextlib import contextmanager
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]


@contextmanager
def isolated_content():
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        (root / 'tools').mkdir()
        for script in ('roster.py', 'export.py'):
            shutil.copyfile(ROOT / 'tools' / script, root / 'tools' / script)
        shutil.copytree(ROOT / 'content', root / 'content')
        (root / 'client').mkdir()
        shutil.copyfile(ROOT / 'client/cards.json', root / 'client/cards.json')
        yield root


def export(root, *flags):
    return subprocess.run([sys.executable, '-B', '-X', 'utf8', 'tools/export.py', *flags],
                          cwd=root, capture_output=True, encoding='utf-8')


def load(file):
    return json.loads(file.read_text(encoding='utf-8'))


class ContentContracts(unittest.TestCase):
    def test_bad_mechanisms(self):
        with isolated_content() as root:
            path = root / 'content/source/effects.json'
            for card, field, value in [('1130822','effect','vendro'), ('1000466','effect','mana_gfit'),
                                       ('1130822','trigger','start'), ('1130822','target','enemy'),
                                       ('1130822','count',0), ('1130822','value',-1)]:
                with self.subTest(card=card,field=field,value=value):
                    effects = load(ROOT / 'content/source/effects.json')
                    effects[card][field] = value
                    path.write_text(json.dumps(effects), encoding='utf-8')
                    result = export(root)
                    self.assertNotEqual(result.returncode,0)
                    self.assertIn(card,result.stderr)
                    self.assertIn(str(value),result.stderr)

    def test_stable_ids_and_explicit_effects(self):
        with isolated_content() as root:
            data = root / 'content/source/catalogue.json'
            cards = load(data)
            roster = root / 'content/config/roster.json'
            expected = roster.read_bytes()
            starter = load(roster)['classes'][0]['deck'][0]
            card = next(c for c in cards['cards'] if c['id']==starter)
            card.update(name='改名不改效果', text='描述文本不参与规则计算')
            data.write_text(json.dumps(cards),encoding='utf-8')
            self.assertEqual(export(root).returncode,0)
            self.assertEqual(roster.read_bytes(), expected)
            for path in ['content/config/cards.json','client/cards.json']:
                rows = load(root / path)
                self.assertEqual(next(c for c in (rows if isinstance(rows,list) else rows['cards'])
                                      if c['id']==starter)['name'],card['name'])
            effects = root / 'content/source/effects.json'
            content = load(effects)
            del content[str(starter)]
            effects.write_text(json.dumps(content),encoding='utf-8')
            self.assertIn(str(starter),export(root).stderr)
            effects.write_text('{"1":{},"1":{}}',encoding='utf-8')
            self.assertIn('Duplicate key',export(root).stderr)

    def test_effect_outputs_and_pools(self):
        with isolated_content() as root:
            effects = root / 'content/source/effects.json'
            cases = (
                ('1000511', 'outputs', {'summon': [9302]}),
                ('1000511', 'outputs', {'equip': [9302.5]}),
                ('1000511', 'outputs', {'equip': [9302 + 2**32]}),
                ('1000511', 'value', 0.25),
                ('1000069', 'value', 9203),
                ('1116713', 'count', 3),
                ('1116713', 'outputs', {'summon': [9226, 9227]}),
                ('1000559', 'outputs', {'enemy': [1000383]}),
                ('1000511', 'spendsCorpses', 1),
                ('1000692', 'outputs', {'transform': [9330, 9331]}),
                ('1000366', 'outputs', {'summon': [1000383]}),
                ('1001186', 'outputs', {'gain': [9353, 9354, 9355, 9356, 99999999]}),
                ('1069637', 'replacementPower', 9305),
                ('1102657', 'pools', [[1000401, 9001], [1000401, 1000401]]),
                ('1103654', 'pools', []),
            )
            for card, key, invalid in cases:
                with self.subTest(card=card, key=key):
                    data = load(ROOT / 'content/source/effects.json')
                    data[card][key] = invalid
                    effects.write_text(json.dumps(data), encoding='utf-8')
                    result = export(root)
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn(card, result.stderr)

    def test_integral_registry_and_roles(self):
        with isolated_content() as root:
            classes = root / 'content/source/classes.json'
            data = load(classes)
            data[0]['deck'][0] += 0.0  # float and int keys compare equal in Python
            classes.write_text(json.dumps(data), encoding='utf-8')
            self.assertIn('Invalid starter IDs', export(root).stderr)
            shutil.copyfile(ROOT/'content/source/classes.json', classes)
            tokens = root / 'content/source/tokens.json'
            original = load(tokens)
            for remove in (True, False):
                data = [row.copy() for row in original]
                if remove:
                    del next(row for row in data if row.get('role') == 'recruit')['role']
                else:
                    next(row for row in data if row['kind'] == 'unit' and 'role' not in row)['role'] = 'recruit'
                tokens.write_text(json.dumps(data), encoding='utf-8')
                result = export(root)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn('role', result.stderr)

    def test_duplicate_and_missing_references(self):
        with isolated_content() as root:
            path = root / 'content/source/catalogue.json'
            cards = load(path)
            cards['cards'][0]['id'] = cards['cards'][1]['id']
            path.write_text(json.dumps(cards), encoding='utf-8')
            self.assertIn('Duplicate card', export(root).stderr)
            shutil.copyfile(ROOT / 'content/source/catalogue.json', path)
            path = root / 'content/source/classes.json'
            heroes = load(path)
            heroes[0]['deck'][0] = 99999999
            path.write_text(json.dumps(heroes), encoding='utf-8')
            self.assertIn('Unknown starter cards', export(root).stderr)
            shutil.copyfile(ROOT / 'content/source/classes.json', path)
            path = root / 'content/source/tokens.json'
            tokens = load(path)
            for row in tokens:
                if row.get('role') == 'bonus_mana':
                    del row['role']
            path.write_text(json.dumps(tokens), encoding='utf-8')
            self.assertIn('Missing required token role', export(root).stderr)

    def test_inspection_reads_the_same_ordered_outputs_as_the_battle(self):
        with isolated_content() as root:
            path = root / 'content/source/effects.json'
            data = load(path)
            # Reordering the existing tokens keeps every token referenced.
            data['1116713']['outputs']['summon'] = [9228, 9226, 9227]
            path.write_text(json.dumps(data), encoding='utf-8')
            result = export(root)
            self.assertEqual(result.returncode, 0, result.stderr)
            battle = load(root / 'content/config/cards.json') + load(root / 'content/config/rules.json')['extras']
            faces = {c['id']: c for c in load(root / 'client/cards.json')['cards']}
            ids = {c['id'] for c in battle}
            self.assertEqual(len(ids), len(faces))
            for c in battle:
                with self.subTest(card=c['id']):
                    self.assertNotIn(c['value'], ids)
                    links = [{'kind': kind, 'card': target}
                             for kind, values in c.get('outputs', {}).items() for target in values]
                    self.assertEqual(faces[c['id']].get('links', []), links)
            self.assertEqual([link['card'] for link in faces[1116713]['links']], [9228, 9226, 9227])

    def test_coverage_is_read_only_and_uses_no_localized_rules_text(self):
        with isolated_content() as root:
            path = root / 'content/config/cards.json'
            path.write_bytes(b'{}')
            listing = export(root, '--coverage')
            self.assertEqual(listing.returncode, 0, listing.stderr)
            rows = json.loads(listing.stdout)
            self.assertEqual(len(rows), 791)
            self.assertEqual(len({c['id'] for c in rows}), len(rows))
            self.assertEqual({c['category'] for c in rows}, {'active','passive','vanilla','deferred'})
            self.assertEqual(sum(c['play'] for c in rows), 673)
            self.assertEqual(sum(c['trigger_control'] for c in rows), 127)
            self.assertTrue(all(c['restore'] and c['suppression'] for c in rows if c['trigger_control']))
            source = root / 'content/source/catalogue.json'
            catalogue = load(source)
            for c in catalogue['cards']:
                c['text'] = '不用于识别规则'
            source.write_text(json.dumps(catalogue), encoding='utf-8')
            self.assertEqual(json.loads(export(root, '--coverage').stdout), rows)
            self.assertEqual(path.read_bytes(), b'{}')

    def test_generated_files(self):
        with isolated_content() as root:
            paths = ['content/config/roster.json','content/config/cards.json',
                     'content/config/rules.json','client/cards.json']
            self.assertEqual(export(root).returncode, 0)
            first = {name: (root / name).read_bytes() for name in paths}
            self.assertEqual(export(root).returncode, 0)
            self.assertEqual({name: (root / name).read_bytes() for name in paths}, first)
            for name in paths:
                path = root / name
                expected = path.read_bytes()
                path.write_bytes(b'{}')
                rejected = export(root,'--check')
                self.assertNotEqual(rejected.returncode,0)
                self.assertIn(path.name,rejected.stderr)
                self.assertEqual(path.read_bytes(),b'{}')
                self.assertEqual(export(root).returncode,0)
                self.assertEqual(path.read_bytes(), expected)
            self.assertEqual(export(root,'--check').returncode,0)


if __name__ == '__main__':
    unittest.main()
