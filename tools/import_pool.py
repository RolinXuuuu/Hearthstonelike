"""Import the two supplied sets, with a locked zhCN metadata reference."""
from __future__ import annotations

import argparse
import json
import re
import unicodedata
import zipfile
from collections import Counter
from hashlib import sha256
from io import BytesIO
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
REFERENCE = '79166712ab431c6dea6019e0422d1e41c8c49359dfde86fcd6f04deb32eeec32'
SETS = {'core': ('CORE',), 'legacy': ('LEGACY', 'EXPERT1')}
TYPES = {'MINION': 'unit', 'WEAPON': 'weapon', 'SPELL': 'spell', 'LOCATION': 'location', 'HERO': 'hero'}
EXPECTED = {'unit': 401, 'spell': 248, 'weapon': 22, 'location': 1, 'hero': 1}


def normalized(name):
    return unicodedata.normalize('NFKC', name).strip()


def index_reference(path):
    source = path.read_bytes()
    if sha256(source).hexdigest() != REFERENCE:
        raise ValueError('Reference changed. Review a version diff before updating the pin.')
    index = {}
    for card in json.loads(source):
        for pack, sets in SETS.items():
            if card['set'] not in sets:
                continue
            key = (pack, normalized(card['name']))
            if key in index:
                raise ValueError(f'Ambiguous identity {key}')
            index[key] = card
    return index


def describe(ref):
    # IDs occupy a new namespace. Never derive IDs from a name or ZIP entry order.
    id_ = 1000000 + ref['dbfId']
    description = re.sub(r'<[^>]*>|\[x\]|[$#]', '', ref.get('text', '')).replace('\n', '')
    description = description.replace('与', '和')
    return {
        'id': id_, 'key': ref['id'], 'name': ref['name'], 'kind': TYPES[ref['type']],
        'classes': ref.get('classes') or [ref['cardClass']], 'cost': ref['cost'],
        'rarity': ref['rarity'], 'attack': ref.get('attack', 0),
        'health': ref.get('health', ref.get('durability', 0)), 'armor': ref.get('armor', 0),
        'races': ref.get('races', []), 'school': ref.get('spellSchool', ''),
        'runes': [ref.get('runeCost', {}).get(k, 0) for k in ('blood', 'frost', 'unholy')],
        'keywords': ref.get('mechanics', []), 'overload': ref.get('overload', 0),
        'artist': ref.get('artist', ''), 'text': description,
    }


def read_pack(path):
    entries = {}
    with zipfile.ZipFile(path) as z:
        for item in z.infolist():
            match = re.fullmatch(r'image_([^/\\]+)\.png', item.filename)
            if not match or item.file_size > 2_000_000:
                raise ValueError(f'Unexpected entry: {item.filename}')
            key = normalized(match[1])
            if key in entries:
                raise ValueError(f'Duplicate within set: {key}')
            entries[key] = (item.filename, z.read(item))
    return entries


def import_pool(core, legacy, reference, dest):
    index = index_reference(reference)
    packs = {'core': read_pack(core), 'legacy': read_pack(legacy)}
    common = packs['core'].keys() & packs['legacy'].keys()
    if (len(packs['core']), len(packs['legacy']), len(common)) != (289, 475, 91):
        raise ValueError('Unexpected set sizes or overlap')
    pictures, rows, missing = {}, [], []
    for name in sorted(packs['core'].keys() | packs['legacy'].keys()):
        pack = 'core' if name in packs['core'] else 'legacy'
        file, blob = packs[pack][name]
        row = describe(index[pack, name])
        row['source'] = dict(pack=pack, file=file, sha256=sha256(blob).hexdigest())
        if name in common:
            row['source']['superseded'] = sha256(packs['legacy'][name][1]).hexdigest()
        if not blob.startswith(b'\x89PNG\r\n\x1a\n'):
            if name != '纳特·帕格' or not blob.startswith(b'<!DOCTYPE html>'):
                raise ValueError(f'Invalid PNG: {file}')
            row['source']['error'] = 'html_instead_of_png'
            missing.append(name)
        else:
            with Image.open(BytesIO(blob), formats=['PNG']) as img:
                if img.size not in ((404, 558), (375, 518)):
                    raise ValueError(f'Unexpected geometry: {file}')
                img.load()
                row['source']['size'] = img.size
            pictures[row['id']] = blob
        rows.append(row)
    if len({c['id'] for c in rows}) != 673 or Counter(c['kind'] for c in rows) != EXPECTED:
        raise ValueError('Card identity or type mismatch')
    source = dest / 'content/source'
    art = dest / 'art/Cards'
    source.mkdir(parents=True, exist_ok=True)
    art.mkdir(parents=True, exist_ok=True)
    for id_, data in pictures.items():
        target = art / f'{id_}.png'
        if not target.exists() or target.read_bytes() != data:
            target.write_bytes(data)
    catalogue = {
        'metadata': {'url': 'https://api.hearthstonejson.com/v1/latest/zhCN/cards.collectible.json',
                     'sha256': REFERENCE},
        'packs': {k: sha256(p.read_bytes()).hexdigest() for k, p in [('core', core), ('legacy', legacy)]},
        'cards': sorted(rows, key=lambda c: c['id']),
    }
    (source / 'catalogue.json').write_text(json.dumps(catalogue, ensure_ascii=False, indent=2) + '\n',
                                           encoding='utf-8', newline='\n')
    print(f'core=289 legacy=384 superseded={len(common)} cards={len(rows)} images={len(pictures)} missing={missing}')


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('core', type=Path)
    cli.add_argument('legacy', type=Path)
    cli.add_argument('reference', type=Path)
    cli.add_argument('--output', type=Path, default=ROOT)
    args = cli.parse_args()
    import_pool(args.core, args.legacy, args.reference, args.output)
