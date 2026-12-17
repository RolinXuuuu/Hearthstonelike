"""Run the Godot desktop input test against deterministic protocol fixtures."""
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


async def exercise(ws):
    req = p.Request.FromString(await ws.recv())
    check_opening(req)
    cards = {card['name']: card for card in CARDS.values()}
    v = p.View(phase=p.VIEW_PHASE_MULLIGAN, remaining_ms=75000, winner=-1)
    me, foe = [v.players.add(faction=hero['id'], power_id=hero['power']['id'], power_cost=2,
                             hp=hp, hand_count=5, connected=True)
               for hero,hp in zip(CATALOGUE['classes'][:2], (28,26))]

    def deal(*names):
        del me.hand[:]
        for i,name in enumerate(names):
            c = cards[name]
            me.hand.add(instance=200 + 100*v.version + i, card=c['id'],
                        cost=c['cost'], attack=c['attack'], health=c['health'])
        me.hand_count = len(me.hand)

    deal('石牙野猪','冰风雪人','法力浮龙','变形术')

    async def step(commands, selected=0):
        del v.legal[:]
        v.legal.extend(commands)
        message = reply(training=True, view=v, ack=v.version, token='test' if v.version == 0 else '')
        await ws.send(message.SerializeToString())
        if not commands:
            await ws.wait_closed()
            return
        req = p.Request.FromString(await asyncio.wait_for(ws.recv(), 8))
        assert (req.op, req.version, req.seq) == (p.ACT, v.version, v.version + 1)
        assert req.command == commands[selected], (req.command, commands[selected])
        print('command', v.version, p.Kind.Name(req.command.kind), req.command.source, req.command.target)
        v.version += 1
        del v.events[:]

    await step([p.Command(kind=p.KEEP, source=i) for i in range(16)], 5)
    me.kept = foe.kept = True
    me.crystals = me.mana = 8
    me.deck_size = foe.deck_size = 13
    deal('火球术','奥术智慧','冰风雪人','变形术','伊瑟拉','寒冰箭','法力浮龙','淡水鳄','精灵弓箭手')
    me.board.add(id=11, card=cards['法力浮龙']['id'], attack=2, hp=2, max_hp=2, ready=True)
    foe.board.add(id=12, card=cards['淡水鳄']['id'], attack=1, hp=2, max_hp=2)
    v.phase, v.turn = p.VIEW_PHASE_MAIN, 8
    await step([p.Command(kind=p.PLAY, instance=me.hand[0].instance, target=t) for t in (2,12)] +
               [p.Command(kind=p.PLAY, source=1, instance=me.hand[1].instance)])
    v.phase, v.skill = p.VIEW_PHASE_DISCOVER, cards['奥术智慧']['id']
    await step([p.Command(kind=p.CHOOSE, target=cards[name]['id'], request=101)
                for name in ('精灵弓箭手','寒冰箭','变形术')], 1)
    v.phase, v.skill = p.VIEW_PHASE_OPTION, cards['野性印记']['id']
    v.option_labels.extend(['攻击 +3','生命 +3'])
    await step([p.Command(kind=p.CHOOSE, target=i, request=102) for i in (1,2)], 1)
    del v.option_labels[:]
    v.phase = p.VIEW_PHASE_TARGET
    await step([p.Command(kind=p.CHOOSE, target=11, request=103)])
    v.phase, v.skill = p.VIEW_PHASE_MAIN, 0
    await step([p.Command(kind=p.ATTACK, source=11, target=12)])
    v.events.add(type=p.EVENT_TYPE_ATTACK, source=11, target=12)
    v.events.add(type=p.EVENT_TYPE_DAMAGE, target=12, value=2)
    v.events.add(type=p.EVENT_TYPE_DEATH, source=12, value=foe.board[0].card)
    del foe.board[:]
    await step([p.Command(kind=p.END)])
    v.phase, v.winner = p.VIEW_PHASE_OVER, 0
    await step([])


async def run(args):
    done = asyncio.Event()

    async def handler(ws):
        await exercise(ws)
        done.set()

    async with serve(handler, '127.0.0.1', 0) as server:
        url = 'ws://127.0.0.1:' + str(server.sockets[0].getsockname()[1])
        with tempfile.TemporaryDirectory() as home:
            env = dict(os.environ, APPDATA=home, XDG_DATA_HOME=home)
            if args.screens:
                env['EMBER_SCREENSHOTS'] = str(ROOT/'out')
            log = Path(home)/"client.log"
            game = await asyncio.create_subprocess_exec(args.godot, *(['--headless'] if args.headless else []), '--path', str(ROOT/'client'),
                '--log-file', str(log), '--resolution', args.resolution, '--script', str(Path(__file__).with_suffix('.gd').resolve()),
                '--', '--server=' + url, env=env, creationflags=0x08000000 if os.name == 'nt' else 0)
            try:
                rc = await asyncio.wait_for(game.wait(), timeout=30)
                assert rc == 0, log.read_text("utf-8")[-1650:]
                print("PASS viewport input, ordered choices and settings persistence", args.resolution)
                await asyncio.wait_for(done.wait(), timeout=1)
            finally:
                if game.returncode is None:
                    game.kill()
                    await game.wait()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('godot')
    parser.add_argument('--resolution', choices=['1280x720','1600x900','1920x1080'], default='1280x720')
    parser.add_argument('--headless', action='store_true')
    parser.add_argument('--screens', action='store_true')
    asyncio.run(run(parser.parse_args()))
