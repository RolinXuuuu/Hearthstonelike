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
        c.pop('source', None)
        c.pop('artist', None)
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
        public.append({k: v for k, v in row.items() if k not in ('trigger', 'script', 'value', 'count', 'target', 'effect')} |
                      {'implemented': row['script'] != 'pending'})
        battle.append(row)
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
