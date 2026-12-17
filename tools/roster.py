"""Build the class and deck contract consumed by all three runtimes."""
import argparse
import json
import hashlib
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def unique_keys(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f'Duplicate key: {key}')
        result[key] = value
    return result


def read(name):
    return json.loads((ROOT/'content/source'/name).read_text(encoding='utf-8'), object_pairs_hook=unique_keys)


def valid_id(n):
    return type(n) is int and 0 < n < 2**31


def build():
    classes = read('classes.json')
    ids = {row['key']: row['id'] for row in classes}
    if (len(ids) != 11 or [c['id'] for c in classes] != list(range(1, 12)) or
            any(not valid_id(h['id']) or not valid_id(h['power']['id']) for h in classes)):
        raise ValueError('Invalid class registry')
    if len({h['power']['id'] for h in classes}) != len(ids):
        raise ValueError('Duplicated power ID')
    ids['NEUTRAL'] = 0
    cards = read('catalogue.json')['cards']
    by_id = {c['id']: c for c in cards}
    if len(by_id) != len(cards) or len({c['name'] for c in cards}) != len(cards):
        raise ValueError('Duplicate card')
    for c in cards:
        if (not valid_id(c['id']) or not isinstance(c['runes'], list) or len(c['runes']) != 3 or
                any(type(n) is not int or not 0 <= n <= 3 for n in c['runes']) or not c['classes']):
            raise ValueError(f"Invalid construction fields: card={c['id']}")
        c['classIds'] = [ids[key] for key in c['classes']]
        c['faction'] = c['classIds'][0]
        c['limit'] = 1 if c['rarity'] == 'LEGENDARY' else 2
        if (0 in c['classIds'] and len(c['classIds']) != 1) or len(set(c['classIds'])) != len(c['classIds']):
            raise ValueError(c['name'])
    for hero in classes:
        deck = hero['deck']
        if not isinstance(deck, list) or not all(map(valid_id, deck)):
            raise ValueError(f"Invalid starter IDs for class {hero['id']}")
        unknown = set(deck).difference(by_id)
        if unknown:
            raise ValueError(f"Unknown starter cards for class {hero['id']}: {sorted(unknown)}")
        group = [by_id[n] for n in deck]
        if len(group) != 30 or not any(hero['id'] in c['classIds'] for c in group):
            raise ValueError(hero['name'])
        for card_id, count in Counter(deck).items():
            c = by_id[card_id]
            if count > c['limit'] or not set(c['classIds']).intersection([0, hero['id']]):
                raise ValueError((hero['id'], card_id))
        if sum(map(max, zip(*(c['runes'] for c in group)))) > 3:
            raise ValueError('Conflicting runes')
    return classes, cards


def write(path, data, check=False):
    text = json.dumps(data, ensure_ascii=False, separators=(',', ':')) + '\n'
    if check:
        if path.read_text(encoding='utf-8') != text:
            raise ValueError(f'Stale file: {path}')
    else:
        path.write_text(text, encoding='utf-8', newline='\n')
    return hashlib.sha256(text.encode('utf-8')).hexdigest()


def export(check=False):
    classes, cards = build()
    # A data centre never needs the combat program or the power's UI text.
    groups = [dict(id=h['id'], preset=h['preset'], deck=h['deck'], power={'id':h['power']['id']}) for h in classes]
    data = {'classes': groups, 'cards': [
        {key: c[key] for key in ('id', 'classIds', 'limit', 'runes')} for c in cards]}
    version = write(ROOT/'content/config/roster.json', data, check)
    print(f"classes={len(classes)} presets={len(classes)} cards={len(cards)} roster={version}")
    return version


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--check', action='store_true')
    export(parser.parse_args().check)
