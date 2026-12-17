"""Desktop battle composition checks. Run after generating out/game_pb2.py."""
import argparse
import asyncio
import os
from pathlib import Path
import sys
import tempfile

from websockets.asyncio.server import serve

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'out'))
import game_pb2 as p
from room_fixture import check_opening, reply, CARDS, CATALOGUE


async def spell(socket, v, cards):
    me, enemy = v.players
    me.faction, me.power_id, me.mana = 2, 9102, 10
    me.weapon = me.weapon_attack = me.durability = me.attack = me.armor = 0
    del me.hand[:]
    del me.board[3:]
    del enemy.board[3:]
    for i, name in enumerate(['火球术', '寒冰箭', '火球术']):
        c = cards[name]
        me.hand.add(instance=400+i, card=c['id'], cost=c['cost'])
    for seq, damage in enumerate([6, 3, 6], 1):
        me.hand_count = len(me.hand)
        del v.legal[:]
        for i, slot in enumerate(me.hand):
            v.legal.add(kind=p.PLAY, source=i, instance=slot.instance, target=2)
        v.legal.add(kind=p.END)
        await socket.send(reply(view=v, ack=seq-1, token='spell' if seq == 1 else '', training=True).SerializeToString())
        req = p.Request.FromString(await socket.recv())
        assert req.op == p.ACT and req.seq == seq and req.version == seq-1, req
        assert req.command == p.Command(kind=p.PLAY, instance=399+seq, target=2), req
        v.version += 1
        played = me.hand.pop(0)
        me.mana -= played.cost
        del v.events[:]
        v.events.add(type=p.EVENT_TYPE_PLAY, source=1, target=2, value=played.card)
        v.events.add(type=p.EVENT_TYPE_CAST, source=1, target=2, value=played.card)
        if enemy.armor:
            v.events.add(type=p.EVENT_TYPE_ARMOR, target=2, value=-enemy.armor)
        enemy.hp -= damage-enemy.armor
        enemy.armor = 0
        v.events.add(type=p.EVENT_TYPE_DAMAGE, target=2, value=damage)
        if seq == 2:
            enemy.frozen = True
            v.events.add(type=p.EVENT_TYPE_STATUS_ADD, target=2, value=p.UNIT_FLAG_FROZEN)
    me.hand_count = 0
    del v.legal[:]
    v.legal.add(kind=p.END)
    await socket.send(reply(view=v, ack=3, training=True).SerializeToString())
    await socket.wait_closed()


async def placement(socket, v, cards):
    me, enemy = v.players
    del me.board[4:]
    del me.hand[:]
    me.hand_count = 2
    for i, name in enumerate(['精灵弓箭手', '冰风雪人']):
        c = cards[name]
        me.hand.add(instance=301+i, card=c['id'], cost=c['cost'], attack=c['attack'], health=c['health'])
    for step, (slot, target) in enumerate([(2, 21), (5, 0)]):
        del v.legal[:]
        for i, card in enumerate(me.hand):
            for victim in [2, 21, 22] if card.instance == 301 else [0]:
                for pos in range(len(me.board)+1):
                    v.legal.add(kind=p.PLAY, source=i, instance=card.instance, target=victim, position=pos)
        v.legal.add(kind=p.END)
        await socket.send(reply(view=v, ack=step, token='placement' if step == 0 else '', training=True).SerializeToString())
        req = p.Request.FromString(await socket.recv())
        assert req.op == p.ACT and req.seq == step+1 and req.version == step, req
        assert req.command == p.Command(kind=p.PLAY, instance=301+step, position=slot, target=target), req
        v.version += 1
        del v.events[:]
        played = me.hand.pop(0)
        me.mana -= played.cost
        me.hand_count -= 1
        me.board.insert(slot, p.Unit(id=31+step, card=played.card, attack=played.attack, hp=played.health, max_hp=played.health))
        v.events.add(type=p.EVENT_TYPE_PLAY, source=1, target=target, value=played.card)
        v.events.add(type=p.EVENT_TYPE_SUMMON, source=1, target=31+step, value=played.card)
        if target:
            enemy.board[0].hp -= 1
            v.events.add(type=p.EVENT_TYPE_DAMAGE, target=target, value=1)
    del v.legal[:]
    v.legal.add(kind=p.END)
    await socket.send(reply(view=v, ack=2, training=True).SerializeToString())
    await socket.wait_closed()


async def rival(socket, v, cards):
    other = v.players[1]
    other.faction, other.power_id = 2, 9102
    v.legal.add(kind=p.END)
    await socket.send(reply(view=v, token='rival', training=True).SerializeToString())
    for step, event in enumerate([p.EVENT_TYPE_PLAY, p.EVENT_TYPE_SECRET], 1):
        act = p.Request.FromString(await socket.recv())
        assert act.seq == step and act.command == p.Command(kind=p.END), act
        del v.events[:]
        v.version = step
        other.hand_count -= 1
        if event == 'secret':
            other.secret_count = 1
        v.events.add(type=event, source=2, value=cards['火球术']['id'] if event == p.EVENT_TYPE_PLAY else 0)
        await socket.send(reply(view=v, ack=step, training=True).SerializeToString())
    await socket.wait_closed()


async def powers(socket, v):
    roster = CATALOGUE['classes']
    me, foe = v.players
    del me.hand[4:]
    me.hand_count = len(me.hand)
    del me.board[3:]
    del foe.board[3:]
    me.weapon = me.weapon_attack = me.durability = me.attack = me.armor = foe.armor = 0
    for hero in roster:
        key, power = hero['id'], CARDS[hero['power']['id']]
        me.power_cost=power['cost']
        target = {2: 2, 5: 1}.get(key, 0)
        me.faction, me.power_id, me.power_used, me.mana = key, power['id'], False, 10
        del v.legal[:]
        del v.events[:]
        v.legal.add(kind=p.POWER, target=target)
        v.legal.add(kind=p.END)
        await socket.send(reply(view=v, ack=v.version, token='fixture' if key == 1 else '', training=True).SerializeToString())
        act = p.Request.FromString(await socket.recv())
        assert act.seq == v.version+1 and act.command == p.Command(kind=p.POWER, target=target), act
        me.power_used = True
        me.mana -= power['cost']
        v.version += 1
        v.events.add(type=p.EVENT_TYPE_CAST, source=1, value=power['id'], target=target)
        if key in (2, 3):
            foe.hp -= key-1
            v.events.add(type=p.EVENT_TYPE_DAMAGE, target=2, value=key-1)
        if key in (1, 9):
            me.armor += 2 if key == 1 else 1
            v.events.add(type=p.EVENT_TYPE_ARMOR, target=1, value=2 if key == 1 else 1)
        if key == 5:
            me.hp += 2
            v.events.add(type=p.EVENT_TYPE_HEAL, target=1, value=2)
        if key in (9, 10):
            me.attack += 1
            v.events.add(type=p.EVENT_TYPE_POWER_DELTA, target=1, value=1)
        del v.legal[0]
        await socket.send(reply(view=v, ack=act.seq, training=True).SerializeToString())
        advance = p.Request.FromString(await socket.recv())
        assert advance.seq == v.version+1 and advance.command == p.Command(kind=p.END), advance
        v.version += 1
        v.turn += 2
    # A restored view may include the last batch, but its presentation is already spent.
    await socket.send(reply(view=v, ack=v.version, token='recovered', training=True).SerializeToString())
    await socket.wait_closed()


async def melee(socket, v, cards):
    me, foe = v.players
    del me.hand[3:]
    me.hand_count = len(me.hand)
    del me.board[:]
    del foe.board[:]
    for i, name in enumerate(['石牙野猪', '恐狼前锋', '冰风雪人', '森金持盾卫士']):
        card = cards[name]
        me.board.add(id=11+i, card=card['id'], attack=card['attack'], hp=card['health'],
                     max_hp=card['health'], flags=[32, 4096, 0, 1][i], ready=True)
    guard = cards['森金持盾卫士']
    foe.board.add(id=21, card=guard['id'], attack=1, flags=2, hp=5, max_hp=5)
    for i, target in enumerate([2, 21, 21, 2]):
        actor = me.board[i]
        del v.legal[:]
        v.legal.add(kind=p.ATTACK, source=actor.id, target=target)
        v.legal.add(kind=p.END)
        await socket.send(reply(view=v, ack=i, token='melee' if i == 0 else '', training=True).SerializeToString())
        req = p.Request.FromString(await socket.recv())
        assert req.op == p.ACT and req.version == i and req.seq == i+1 and req.command == v.legal[0], req
        del v.events[:]
        v.version += 1
        actor.ready = False
        v.events.add(type=p.EVENT_TYPE_ATTACK, source=actor.id, target=target)
        if target == 2:
            loss = min(foe.armor, actor.attack)
            foe.hp -= actor.attack-loss
            foe.armor -= loss
            if loss:
                v.events.add(type=p.EVENT_TYPE_ARMOR, target=2, value=-loss)
            v.events.add(type=p.EVENT_TYPE_DAMAGE, target=2, value=actor.attack)
        else:
            victim = foe.board[0]
            if victim.flags & p.UNIT_FLAG_SHIELD:
                victim.flags &= ~p.UNIT_FLAG_SHIELD
                v.events.add(type=p.EVENT_TYPE_BLOCK, target=21)
                v.events.add(type=p.EVENT_TYPE_STATUS_REMOVE, target=21, value=p.UNIT_FLAG_SHIELD)
            else:
                victim.hp -= actor.attack
                v.events.add(type=p.EVENT_TYPE_DAMAGE, target=21, value=actor.attack)
            actor.hp -= victim.attack
            v.events.add(type=p.EVENT_TYPE_DAMAGE, target=actor.id, value=victim.attack)
    del v.legal[:]
    v.legal.add(kind=p.END)
    await socket.send(reply(view=v, ack=v.version, training=True).SerializeToString())
    await socket.wait_closed()


async def transmute(socket, v, cards):
    me, foe = v.players
    me.faction, me.power_id, me.mana = 7, 9107, 10
    del me.hand[:]
    me.hand_count = 3
    me.board[4].hp = 2
    me.durability = 1
    foe.secret_count = 1
    for i, name in enumerate(['变形术', '妖术', '妖术']):
        me.hand.add(instance=701+i, card=cards[name]['id'], cost=2)
    v.events.add(type=p.EVENT_TYPE_SECRET, source=2, value=cards['火球术']['id'])
    v.legal.add(kind=p.PLAY, instance=701, target=23)
    await socket.send(reply(view=v, room='291030', token='forms', training=True).SerializeToString())
    for seq, (victim, form) in enumerate(((foe.board[2], 9201), (me.board[3], 9202), (foe.board[2], 9202)), 1):
        req = p.Request.FromString(await socket.recv())
        assert req.seq == seq and req.version == seq-1 and req.command == p.Command(
            kind=p.PLAY, instance=700+seq, target=victim.id), req
        cast = me.hand.pop(0)
        me.mana -= cast.cost
        me.hand_count -= 1
        v.version += 1
        del v.events[:]
        del v.legal[:]
        victim.card = form
        victim.attack = int(form == 9201)
        victim.hp = victim.max_hp = 1
        victim.flags = p.UNIT_FLAG_GUARD if form == 9202 else 0
        for kind in (p.EVENT_TYPE_PLAY, p.EVENT_TYPE_CAST, p.EVENT_TYPE_TRANSFORM):
            v.events.add(type=kind, source=0 if kind == p.EVENT_TYPE_TRANSFORM else 1, target=victim.id,
                         value=form if kind == p.EVENT_TYPE_TRANSFORM else cast.card)
        if me.hand:
            v.legal.add(kind=p.PLAY, instance=me.hand[0].instance, target=14 if seq == 1 else 23)
        else:
            v.legal.add(kind=p.END)
        await socket.send(reply(view=v, room='291030', ack=seq, training=True).SerializeToString())
    req = p.Request.FromString(await socket.recv())
    assert req.seq == 4 and req.command.kind == p.END, req
    del v.events[:]
    v.turn = 13
    v.version += 1
    await socket.send(reply(view=v, room='291030', ack=4, token='restored', training=True).SerializeToString())
    await socket.wait_closed()


async def reuse(socket, v, cards):
    me, foe = v.players
    del me.hand[2:]
    me.hand_count = 2
    me.hand[1].CopyFrom(me.hand[0])
    me.hand[1].instance = 201
    v.legal.add(kind=p.END)
    await socket.send(reply(view=v, token='initial', training=True).SerializeToString())
    await asyncio.sleep(1.35)
    foe.connected = False
    v.remaining_ms -= 1000
    await socket.send(reply(view=v, training=True).SerializeToString())
    for seq in range(1, 6):
        req = p.Request.FromString(await asyncio.wait_for(socket.recv(), 8))
        assert (req.op, req.version, req.seq)==(p.ACT, seq-1, seq), req
        assert req.command == p.Command(kind=p.END), req
        if seq == 1:
            del me.hand[0]
        elif seq == 2:
            me.board[0].card = cards['冰风雪人']['id']
        elif seq == 3:
            me.board[0].id = 31
        elif seq == 4:
            returned = me.board.pop(0)
            me.hand.add(instance=303,card=returned.card,cost=4,attack=4,health=5)
        me.hand_count = len(me.hand)
        v.version = seq
        v.turn += 2
        await socket.send(reply(view=v, ack=seq, token='restored' if seq==5 else '', training=True).SerializeToString())
    await socket.wait_closed()


async def battle(socket, scenario):
    req = p.Request.FromString(await socket.recv())
    check_opening(req)
    cards = {card['name']:card for card in CARDS.values()}
    v = p.View(phase=p.VIEW_PHASE_MAIN, turn=12, remaining_ms=75000, winner=-1)
    player = v.players.add(faction=10, hp=23, armor=8, mana=8, crystals=10, deck_size=11,
                           hand_count=10, connected=True, power_id=9110, kept=True,
                           attack=2, weapon=cards['奥达奇战刃']['id'], weapon_attack=2, durability=3)
    other = v.players.add(faction=11, hp=19, mana=2, crystals=9, hand_count=7, kept=True,
                          armor=2, corpses=7, deck_size=13, connected=True, power_id=9111)
    for i, name in enumerate('幽灵视觉 石牙野猪 混乱打击 奥达奇战刃 混乱新星 冰风雪人 火色魔印奔行者 暴风城骑士 银色指挥官 眼棱'.split()):
        card = cards[name]
        player.hand.add(instance=200+i, card=card['id'], cost=card['cost'],
                        attack=card['attack'], health=card['health'])

    def army(side, offset, names, flags):
        for i, (name, mask) in enumerate(zip(names.split(), flags, strict=True)):
            card = cards[name]
            side.board.add(id=offset+i, card=card['id'], attack=card['attack'], hp=card['health'],
                           max_hp=card['health'], flags=mask, ready=side is player)

    army(player, 11, '银色侍从 狼人渗透者 森金持盾卫士 恐狼前锋 冰风雪人 石拳食人魔 风怒鹰身人',
         [p.UNIT_FLAG_SHIELD, p.UNIT_FLAG_HIDDEN, p.UNIT_FLAG_GUARD, p.UNIT_FLAG_ADJACENT,
          p.UNIT_FLAG_FROZEN, p.UNIT_FLAG_LIFE_STEAL, p.UNIT_FLAG_WINDFURY])
    army(other, 21, '扛包收尸人 鱼人木乃伊 石牙野猪 堕寒男爵 食人魔法师 牛头人战士 银色指挥官',
         [0, p.UNIT_FLAG_REBORN, p.UNIT_FLAG_CHARGE, p.UNIT_FLAG_FROZEN,
          p.UNIT_FLAG_SPELL_POWER, p.UNIT_FLAG_GUARD | p.UNIT_FLAG_ENRAGED, p.UNIT_FLAG_SHIELD | p.UNIT_FLAG_CHARGE])
    if scenario in ('transmute', 'simple'):
        return await transmute(socket, v, cards)
    if scenario == 'reuse':
        return await reuse(socket, v, cards)
    if scenario == 'placement':
        return await placement(socket, v, cards)
    if scenario == 'melee':
        return await melee(socket, v, cards)
    if scenario == 'journal':
        v.legal.add(kind=p.END)
        v.events.add(type=p.EVENT_TYPE_PLAY, source=2, value=cards['火球术']['id'], target=1)
        v.events.add(type=p.EVENT_TYPE_ATTACK, source=1, target=2)
        v.events.add(type=p.EVENT_TYPE_ATTACK, source=21, target=11)
        v.events.add(type=p.EVENT_TYPE_CAST, source=1, value=9110)
        v.events.add(type=p.EVENT_TYPE_PLAY, source=2, value=cards['寒冰箭']['id'], target=13)
        v.events.add(type=p.EVENT_TYPE_ATTACK, source=13, target=26)
        v.events.add(type=p.EVENT_TYPE_SECRET, source=2, value=cards['火球术']['id'])
        v.events.add(type=p.EVENT_TYPE_ATTACK, source=14, target=23)
        await socket.send(reply(view=v, room='164251', token='journal', training=True).SerializeToString())
        for i in [1, 2]:
            req = p.Request.FromString(await socket.recv())
            assert req.command == p.Command(kind=p.END) and req.seq == i, req
            del v.events[:]
            v.version = i
            if i == 1:
                v.events.add(type=p.EVENT_TYPE_PLAY, source=1, value=cards['冰风雪人']['id'])
            await socket.send(reply(view=v, room='164251', ack=i, token='new' if i == 2 else '', training=True).SerializeToString())
        await socket.wait_closed()
        return
    if scenario == 'powers':
        return await powers(socket, v)
    if scenario == 'rival':
        return await rival(socket, v, cards)
    if scenario == 'inspect':
        player.hand[9].cost = 0
        player.board[4].hp = 2
    if scenario == 'spell':
        return await spell(socket, v, cards)
    if scenario == 'mana':
        player.faction, player.power_id = 7, 9107
        player.crystals, player.locked, player.mana, player.overload = 7, 2, 6, 1
        del player.hand[:]
        player.hand_count = 0
        v.legal.add(kind=p.END)
        await socket.send(reply(view=v, token='mana', training=True).SerializeToString())
        req = p.Request.FromString(await socket.recv())
        assert req.command == p.Command(kind=p.END) and req.seq == 1, req
        v.version = 1
        v.turn += 2
        player.crystals, player.locked, player.mana, player.overload = 8, 1, 7, 0
        v.events.add(type=p.EVENT_TYPE_TURN, source=1)
        await socket.send(reply(view=v, ack=1, training=True).SerializeToString())
        await socket.wait_closed()
        return
    v.legal.extend([p.Command(kind=p.ATTACK, source=i, target=26) for i in [1, 11, 13, 14, 16, 17]])
    v.legal.add(kind=p.POWER)
    v.legal.add(kind=p.END)
    if scenario == 'impact':
        other.board[5].flags &= ~p.UNIT_FLAG_GUARD
        v.legal.add(kind=p.ATTACK, source=16, target=2)
    await socket.send(reply(view=v, token='fixture', training=True).SerializeToString())
    if scenario == 'wind':
        async for unexpected in socket:
            raise AssertionError(p.Request.FromString(unexpected))
        return
    if scenario == 'draw':
        req = p.Request.FromString(await socket.recv())
        assert req.op == p.ACT and req.seq == 1 and req.command == p.Command(kind=p.END), req
        v.version, v.winner, v.phase = 1, 2, p.VIEW_PHASE_OVER
        del v.legal[:]
        await socket.send(reply(view=v, ack=1, training=True).SerializeToString())
        # Simulate an authoritative refresh after a disconnect on the final step.
        await asyncio.sleep(1.7)
        await socket.send(reply(view=v, ack=1, training=True, token='recovered').SerializeToString())
        async for unexpected in socket:
            raise AssertionError(p.Request.FromString(unexpected))
        return
    if scenario == 'clock':
        req = p.Request.FromString(await socket.recv())
        assert req.op == p.ACT and req.seq == 1 and req.command == p.Command(kind=p.END), req
        v.version = 1
        v.turn += 1
        v.actor = v.active = 1
        v.remaining_ms = 9400
        del v.legal[:]
        v.events.add(type=p.EVENT_TYPE_TURN, source=2)
        await socket.send(reply(view=v, ack=req.seq, training=True).SerializeToString())
        async for unexpected in socket:
            raise AssertionError(p.Request.FromString(unexpected))
        return
    if scenario == 'seal':
        for seq, kind in enumerate([p.POWER, p.END], 1):
            req = p.Request.FromString(await socket.recv())
            assert req.op == p.ACT and req.seq == seq and req.command == p.Command(kind=kind), req
            v.version += 1
            del v.events[:]
            del v.legal[:]
            v.legal.add(kind=p.END)
            player.power_used = kind == p.POWER
            if player.power_used:
                player.attack += 1
                player.mana -= 1
                v.events.add(type=p.EVENT_TYPE_CAST, source=1, value=9110)
                v.events.add(type=p.EVENT_TYPE_POWER_DELTA, target=1, value=1)
            else:
                v.turn += 2
                player.attack -= 1
                player.mana = 10
                v.events.add(type=p.EVENT_TYPE_TURN, source=1)
                v.legal.add(kind=p.POWER)
            await socket.send(reply(view=v, ack=seq, training=True).SerializeToString())
    if scenario == 'impact':
        action = p.Request.FromString(await socket.recv())
        assert action.op == p.ACT and action.command == p.Command(kind=p.ATTACK, source=16, target=2), action
        v.version += 1
        other.armor, other.hp = 0, 15
        player.board[5].ready = False
        del v.legal[:]
        v.legal.add(kind=p.END)
        v.events.add(type=p.EVENT_TYPE_ATTACK, source=16, target=2)
        v.events.add(type=p.EVENT_TYPE_ARMOR, target=2, value=-2)
        v.events.add(type=p.EVENT_TYPE_DAMAGE, target=2, value=6)
        await socket.send(reply(view=v, ack=action.seq, training=True).SerializeToString())
    await socket.wait_closed()


async def award_match(socket, index, deck):
    req = p.Request.FromString(await socket.recv())
    check_opening(req)
    assert not (req.seq or req.room or req.token), req
    if not deck:
        deck.extend(req.deck)
    assert list(req.deck) == deck
    if index == 1:
        await socket.send(reply(error='TICKET').SerializeToString())
        await socket.wait_closed()
        return
    slot = index - int(index > 1)
    faction, winner = 1 + slot // 3, slot % 3
    room = str(700000 + slot)
    v = p.View(phase=p.VIEW_PHASE_MAIN, turn=8, remaining_ms=75000, winner=-1)
    for side in range(2):
        hero = faction if side == 0 else 2
        v.players.add(faction=hero, hp=23, mana=5, crystals=5, deck_size=18, connected=True, power_id=9100+hero, kept=True)
    v.legal.add(kind=p.END)
    await socket.send(reply(view=v, room=room, token='seat'+room, training=True).SerializeToString())
    action = p.Request.FromString(await socket.recv())
    assert action.seq == 1 and action.version == 0 and action.command == p.Command(kind=p.END), action
    v.phase, v.winner, v.version = p.VIEW_PHASE_OVER, winner, 1
    del v.legal[:]
    v.events.add(type=p.EVENT_TYPE_PLAY, source=2, value=1000090)
    await socket.send(reply(view=v, room=room, ack=1, training=True).SerializeToString())
    async for unexpected in socket:
        raise AssertionError(p.Request.FromString(unexpected))


async def run(args):
    done = asyncio.Event()
    connections, deck, finished = 0, [], set()

    async def handler(socket):
        nonlocal connections
        index = connections
        connections += 1
        if args.scenario == 'awards':
            await award_match(socket, index, deck)
            finished.add(index)
            if len(finished) == 34:
                done.set()
        else:
            await battle(socket, args.scenario)
            done.set()

    output = (args.report or ROOT / 'out' / ('meridian-' + args.resolution + ('-uncapped' if args.uncapped else '')
                             + ('-' + args.scenario if args.scenario else ''))).resolve()
    output.mkdir(parents=True, exist_ok=True)
    async with serve(handler, '127.0.0.1', 0) as server:
        port = server.sockets[0].getsockname()[1]
        with tempfile.TemporaryDirectory() as home:
            env = dict(os.environ, APPDATA=home, XDG_DATA_HOME=home, BATTLE_SHOTS=str(output), BATTLE_TEST=args.scenario)
            log = output / 'client.log'
            flags = ['--disable-vsync', '--max-fps', '0'] if args.uncapped else []
            if args.headless:
                flags.append('--headless')
            if args.record:
                flags.extend(['--write-movie', str(output/'battle.avi'), '--fixed-fps', '60'])
            game = await asyncio.create_subprocess_exec(args.godot, *flags, '--path', str(ROOT/'client'), '--log-file', str(log),
                '--resolution', args.resolution, '--script', str(Path(__file__).with_suffix('.gd').resolve()),
                '--', '--scene=play', f'--server=ws://127.0.0.1:{port}', env=env,
                creationflags=0x08000000 if os.name == 'nt' else 0)
            try:
                result = await asyncio.wait_for(game.wait(), 210 if args.scenario == 'awards' else 45)
                assert result == 0, log.read_text('utf-8')[-1600:]
                await asyncio.wait_for(done.wait(), 3)
                if args.scenario == 'awards':
                    assert connections == 34 and finished == set(range(34))
                report = log.read_text('utf-8')
                assert 'ERROR:' not in report and ('PASS ' + (args.scenario or 'full board')) in report, report[-1000:]
                print(report)
            finally:
                if game.returncode is None:
                    game.kill()
                    await game.wait()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('godot')
    parser.add_argument('--resolution', default='1920x1080')
    parser.add_argument('--report', type=Path)
    parser.add_argument('--headless', action='store_true')
    parser.add_argument('--uncapped', action='store_true')
    parser.add_argument('--scenario', choices=['reuse', 'impact', 'placement', 'seal', 'spell', 'clock', 'mana', 'draw', 'inspect', 'wind', 'powers', 'rival', 'melee', 'poses', 'journal', 'awards', 'transmute', 'simple'], default='')
    parser.add_argument('--record', action='store_true')
    args=parser.parse_args()
    if args.headless and (args.record or args.scenario in ('','inspect','poses')):
        parser.error('This scenario requires a renderer')
    asyncio.run(run(args))
