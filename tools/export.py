"""Compile the frozen card sources for the battle engine and desktop client."""
import argparse
import re
from roster import ROOT, build, export, read, write


PASSIVES = {'嘲讽': 'TAUNT', '冲锋': 'CHARGE', '圣盾': 'DIVINE_SHIELD', '风怒': 'WINDFURY',
            '潜行': 'STEALTH', '吸血': 'LIFESTEAL', '复生': 'REBORN', '突袭': 'RUSH', '法术伤害+1': 'SPELLPOWER',
            '剧毒': 'POISONOUS', '扰魔': 'ELUSIVE', '无法攻击': 'CANT_ATTACK'}
PASSIVE_TEXT = re.compile('|'.join(map(re.escape, PASSIVES)))


def passive_only(card):
    if card['kind'] not in ('unit', 'weapon'):
        return False
    text = re.sub('[，。 ]', '', card['text'])
    tags = PASSIVE_TEXT.findall(text)
    return (''.join(tags) == text and sorted(PASSIVES[tag] for tag in tags) == sorted(card['keywords'])
            and (card['kind'] == 'unit' or tags in ([], ['吸血'])))


def related(row):
    """Public, fixed outputs of the rule. A crop source is never a rule link."""
    script, effect = row['script'], row.get('effect', '')
    base = row['value']
    if 'outputs' in row:
        return [(kind, target) for kind, targets in row['outputs'].items() for target in targets]
    if script == 'hero_power':
        outputs = {'recruit': [9001], 'dagger': [9002], 'totem': [9003, 9004, 9005, 9006], 'ghoul': [9007]}
        return [('equip' if effect == 'dagger' else 'summon', target) for target in outputs.get(effect, [])]
    if script == 'hero_buff' and effect == 'growth':
        return [('gain', 9009)]
    if script == 'piles' and effect in ('add', 'fill_hand'):
        return [('gain', base)]
    if script == 'lasting' and effect in ('grove', 'mount'):
        return [('legacy', base)]
    if script == 'conjure' or (script == 'branches' and base):
        variants = row['count'] if effect == 'sequence' else 2 if effect in ('otters', 'upgrade', 'shapeshift') else 1
        kind = 'transform' if effect in ('transform', 'shapeshift') else 'enemy' if effect == 'enemy' else 'summon'
        return [(kind, base + offset) for offset in range(variants)]
    return []


def add_links(battle, public):
    by_id = {row['id']: row for row in battle}
    received = set()
    for row, face in zip(battle, public, strict=True):
        for kind, target in related(row):
            card = by_id.get(target)
            if not card or card['script'] == 'pending' or card['kind'] == 'power' or (
                kind != 'gain' and card['kind'] != ('weapon' if kind == 'equip' else 'unit')):
                raise ValueError(f"Invalid inspection link: {row['id']} -> {target}")
            face.setdefault('links', []).append({'card': target, 'kind': kind})
            received.add(target)
    # The second player receives 9008 directly. Seedlings are reserved for Living Roots.
    reserved = {9219} if by_id[1076289]['script'] == 'pending' else set()
    orphans = {c['id'] for c in battle if 'classIds' not in c and c['kind'] != 'power'} - received
    if orphans != reserved | {9008}:
        raise ValueError(f'Unreviewed token origins: {sorted(orphans)}')


def compile_cards():
    classes, cards = build()
    extras = read('tokens.json')
    for h in classes:
        power = h['power']
        extras.append(dict(power, faction=h['id'], kind='power', script='hero_power'))
    effects = read('effects.json')
    unknown = set(effects).difference(c['name'] for c in cards)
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
        if c['name'] in effects:
            row.update(effects[c['name']])
        elif 'classIds' in c and not passive_only(c):
            row['script'] = 'pending'
        if row['script'] != 'pending' and not (ROOT/'content/scripts'/f"{row['script']}.lua").is_file():
            raise ValueError(f"Missing script: {row['script']}")
        public.append({k: v for k, v in row.items() if k not in ('trigger', 'script', 'value', 'count', 'target', 'effect', 'outputs', 'spendsCorpses')} |
                      {'implemented': row['script'] != 'pending'})
        if source:
            public[-1].update(pack=source['pack'], artist=artist)
            if source['pack'] == 'core':
                row['core'] = True
        battle.append(row)
    add_links(battle, public)
    return classes, battle[:len(cards)], battle[len(cards):], public


def generate(check=False):
    classes, cards, extras, public = compile_cards()
    export(check)
    write(ROOT/'content/config/cards.json', cards, check)
    write(ROOT/'content/config/rules.json', {'extras': extras}, check)
    write(ROOT/'client/cards.json', {'classes': classes, 'cards': public}, check)
    required = {id_ for h in classes for id_ in h['deck']}
    pending = {c['id'] for c in cards if c['script'] == 'pending'}
    print(f'collectibles={len(cards)} tokens_and_powers={len(extras)} '
          f'starter_unique={len(required)} pending_starters={len(required & pending)} pending_total={len(pending)}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--check', action='store_true')
    generate(parser.parse_args().check)
