"""Compile the frozen card sources for the battle engine and desktop client."""
import argparse
import hashlib
import json
from roster import ROOT, build, export, read, valid_id, write


def validate_ability(row, contracts):
    if not valid_id(row['id']) or type(row['faction']) is not int:
        raise ValueError(f"Invalid card or faction identifier: card={row['id']}")
    if row['kind'] in ('unit','location') and row['health'] <= 0:
        raise ValueError(f"Invalid health: card={row['id']}")
    if 'spendsCorpses' in row and type(row['spendsCorpses']) is not bool:
        raise ValueError(f"Invalid spendsCorpses: card={row['id']}")
    script, effect = row['script'], row.get('effect', '')
    spec = contracts.get(script, {}).get(effect, {})
    pattern = f"{row['trigger']}/{row['target']}"
    if pattern not in spec.get('windows', []):
        raise ValueError(f"card={row['id']} script={script} effect={effect} trigger/target={pattern} not registered")
    outputs = row.get('outputs', {})
    if not isinstance(outputs, dict) or any(not isinstance(ids, list) or any(type(i) is not int for i in ids)
                                           for ids in outputs.values()) or (
            {kind: len(ids) for kind, ids in outputs.items()} != spec.get('outputs', {})):
        raise ValueError(f"card={row['id']} invalid outputs for {script}/{effect}")
    if ('replacementPower' in row) != spec.get('replacementPower', False):
        raise ValueError(f"card={row['id']} invalid power replacement")
    pools = row.get('pools', [])
    if not isinstance(pools, list) or len(pools) != spec.get('pools', 0):
        raise ValueError(f"card={row['id']} invalid pool count")
    if 'trait' in row and row['trait'] != 'cleave':
        raise ValueError(f"card={row['id']} invalid trait")
    for field, low, high in [('value', *spec.get('value', [0, 0])), ('count', *spec.get('count', [1, 1])),
                             ('cost', 0, 100), ('attack', 0, 100), ('health', 0, 100), ('overload', 0, 10)]:
        n = row.get(field, 0)
        if type(n) is not int or not low <= n <= high:
            raise ValueError(f"card={row['id']} {field}={n} outside [{low}, {high}]")


def add_links(battle, public):
    by_id = {row['id']: row for row in battle}
    received = set()
    for row, face in zip(battle, public, strict=True):
        if 'replacementPower' in row:
            power = row['replacementPower']
            if type(power) is not int or by_id.get(power, {}).get('kind') != 'power':
                raise ValueError(f"card={row['id']} invalid power reference")
        for pool in row.get('pools', []):
            if (not isinstance(pool, list) or not 2 <= len(pool) <= 10 or
                    any(type(id_) is not int or 'classIds' not in by_id.get(id_, {}) for id_ in pool)):
                raise ValueError(f"card={row['id']} invalid pool")
        for kind, targets in row.get('outputs', {}).items():
            for target in targets:
                card = by_id.get(target)
                if not card or card['kind'] == 'power' or (
                    kind != 'gain' and card['kind'] != ('weapon' if kind == 'equip' else 'unit')):
                    raise ValueError(f"Invalid inspection link: {row['id']} -> {target}")
                face.setdefault('links', []).append({'card': target, 'kind': kind})
                received.add(target)
    # The second player's card is dealt by the rules and has no parent card.
    roles = {}
    for row in battle:
        if 'role' not in row:
            continue
        key = row['role']
        expected = {'bonus_mana': 'spell', 'recruit': 'unit'}.get(key)
        if key in roles or row['kind'] != expected or 'classIds' in row:
            raise ValueError(f"card={row['id']} invalid role {key}")
        roles[key] = row['id']
    if set(roles) != {'bonus_mana', 'recruit'}:
        raise ValueError('Missing required token role')
    orphans = {c['id'] for c in battle if 'classIds' not in c and c['kind'] != 'power'} - received
    if orphans != {roles['bonus_mana']}:
        raise ValueError(f'Unreviewed token origins: {sorted(orphans)}')


def compile_cards():
    classes, cards = build()
    extras = read('tokens.json')
    for h in classes:
        power = h['power']
        extras.append(dict(power, faction=h['id'], kind='power', script='hero_power'))
    effects = read('effects.json')
    contracts = read('abilities.json')
    unknown = set(effects).difference(str(c['id']) for c in cards)
    if unknown:
        raise ValueError(f'Unknown cards: {sorted(unknown)}')
    public = []
    battle = []
    names = set()
    ids = set()
    for c in cards + extras:
        if c['name'] in names or c['id'] in ids:
            raise ValueError(c['name'])
        ids.add(c['id'])
        names.add(c['name'])
        source = c.pop('source', None)
        artist = c.pop('artist', '')
        c.pop('classes', None)
        if 'SECRET' in c.get('keywords', []):
            c['kind'] = 'secret'
        row = dict(text='', attack=0, health=0, cost=0, art=str(c['id']), value=0, count=1,
                   target='none', trigger='enter' if c['kind'] == 'unit' else 'play', script='none')
        row.update(c)
        if c['kind'] == 'unit' and 'BATTLECRY' in c.get('keywords', []):
            row['trigger'] = 'enterDeath' if 'DEATHRATTLE' in c['keywords'] else 'battlecry'
        if 'classIds' in c:
            mechanic = effects.get(str(c['id']))
            allowed = {'script','effect','value','target','trigger','count','outputs','spendsCorpses','pools','trait','text','replacementPower'}
            if not mechanic or 'script' not in mechanic or set(mechanic)-allowed:
                raise ValueError(f"Missing or invalid effect: card={c['id']} {c['name']}")
            row.update(mechanic)
        validate_ability(row, contracts)
        if not (ROOT/'content/scripts'/f"{row['script']}.lua").is_file():
            raise ValueError(f"Missing script for {c['name']}: {row['script']}")
        public.append({k: v for k, v in row.items() if k not in ('trigger', 'script', 'value', 'count', 'target', 'effect', 'outputs', 'spendsCorpses', 'pools', 'trait', 'role', 'replacementPower')})
        if source:
            public[-1].update(pack=source['pack'], artist=artist)
            if source['pack'] == 'core':
                row['core'] = True
        battle.append(row)
    add_links(battle, public)
    return classes, battle[:len(cards)], battle[len(cards):], public


def coverage():
    """List test selection from the validated source. This does not run tests."""
    _, cards, extras, _ = compile_cards()
    for row in cards + extras:
        if row['kind'] == 'secret' or row['trigger'] not in ('enter', 'battlecry', 'play'):
            kind = 'deferred'
        elif row['script'] != 'none':
            kind = 'active'
        elif row.get('effect') or row.get('keywords') or row.get('trait'):
            kind = 'passive'
        else:
            kind = 'vanilla'
        yield dict(id=row['id'], name=row['name'], category=kind,
                   script=row['script'], effect=row.get('effect', ''), trigger=row['trigger'],
                   target=row['target'], play='classIds' in row, trigger_control=kind == 'deferred',
                   suppression=kind == 'deferred', restore='classIds' in row or kind == 'deferred')


def generate(check=False):
    classes, cards, extras, public = compile_cards()
    version = export(check)
    # One construction source. Combat rows cannot override limits or runes.
    combat = [{k:v for k,v in row.items() if k not in ('classIds','limit','runes')} for row in cards]
    write(ROOT/'content/config/cards.json', combat, check)
    display = [dict(h, power={'id': h['power']['id'], 'style': h['power']['effect']}) for h in classes]
    # Only fields fully supplied by the room may vary without a new desktop catalogue.
    fixed = [{key: value for key, value in face.items() if key not in ('name','text','cost','attack','health')}
             for face in public]
    edition = hashlib.sha256(json.dumps([fixed, display], ensure_ascii=False, sort_keys=True,
                                       separators=(',', ':')).encode('utf-8')).hexdigest()
    write(ROOT/'content/config/rules.json', {'extras': extras, 'catalogueVersion': edition}, check)
    write(ROOT/'client/cards.json', {'classes': display, 'cards': public, 'rosterVersion': version,
                                    'catalogueVersion': edition}, check)
    required = {id_ for h in classes for id_ in h['deck']}
    print(f'collectibles={len(cards)} tokens_and_powers={len(extras)} starter_unique={len(required)}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--check', action='store_true')
    mode.add_argument('--coverage', action='store_true',
                      help='print per-card test selection as JSON, without writing exports')
    args = parser.parse_args()
    if args.coverage:
        print(json.dumps(list(coverage()), ensure_ascii=False, indent=2))
    else:
        generate(args.check)
