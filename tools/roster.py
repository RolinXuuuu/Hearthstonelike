"""Build the class and deck contract consumed by all three runtimes."""
import argparse
import json
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def read(name):
    return json.loads((ROOT/'content/source'/name).read_text(encoding='utf-8'))


def build():
    classes = read('classes.json')
    ids = {row['key']: row['id'] for row in classes}
    if len(ids) != 11 or [c['id'] for c in classes] != list(range(1, 12)):
        raise ValueError('Invalid class registry')
    if len({h['power']['id'] for h in classes}) != len(ids):
        raise ValueError('Duplicated power ID')
    ids['NEUTRAL'] = 0
    cards = read('catalogue.json')['cards']
    by_name = {c['name']: c for c in cards}
    if len(by_name) != len(cards) or len({c['id'] for c in cards}) != len(cards):
        raise ValueError('Duplicate card')
    for c in cards:
        c['classIds'] = [ids[key] for key in c['classes']]
        c['faction'] = c['classIds'][0]
        c['limit'] = 1 if c['rarity'] == 'LEGENDARY' else 2
        if (0 in c['classIds'] and len(c['classIds']) != 1) or len(set(c['classIds'])) != len(c['classIds']):
            raise ValueError(c['name'])
    for hero in classes:
        names = hero.pop('pairs').split()*2 + hero.pop('singles', '').split()
        group = [by_name[n] for n in names]
        if len(group) != 30 or not any(hero['id'] in c['classIds'] for c in group):
            raise ValueError(hero['name'])
        for name, count in Counter(names).items():
            c = by_name[name]
            if count > c['limit'] or not set(c['classIds']).intersection([0, hero['id']]):
                raise ValueError((hero['name'], name))
        if sum(map(max, zip(*(c['runes'] for c in group)))) > 3:
            raise ValueError('Conflicting runes')
        hero['deck'] = [c['id'] for c in group]
    return classes, cards


def write(path, data, check=False):
    text = json.dumps(data, ensure_ascii=False, separators=(',', ':')) + '\n'
    if check:
        if path.read_text(encoding='utf-8') != text:
            raise ValueError(f'Stale file: {path}')
    else:
        path.write_text(text, encoding='utf-8', newline='\n')


def export(check=False):
    classes, cards = build()
    data = {'classes': classes, 'cards': [
        {key: c[key] for key in ('id', 'classIds', 'limit', 'runes')} for c in cards]}
    write(ROOT/'content/config/roster.json', data, check)
    print(f"classes={len(classes)} presets={len(classes)} cards={len(cards)}")


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--check', action='store_true')
    export(parser.parse_args().check)
