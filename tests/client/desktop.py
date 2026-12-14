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


async def exercise(ws):
    req = p.Request.FromString(await ws.recv())
    assert req.op == p.BOT and len(req.deck) == 30
    v = p.View(phase='mulligan', remaining_ms=75000)
    me = v.players.add(faction=1, hp=28, hand=[10001, 10003, 10026, 10036], hand_count=4, connected=True)
    foe = v.players.add(faction=2, hp=26, hand_count=5, connected=True)

    async def step(commands, selected=0):
        del v.legal[:]
        v.legal.extend(commands)
        reply = p.Reply(training=True, view=v, ack=v.version, token='test' if v.version == 0 else '')
        await ws.send(reply.SerializeToString())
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
    me.hand[:] = [10015,10024,10001,10018,10031,10025,10026,10027,10028]
    me.hand_count = len(me.hand)
    me.board.add(id=11, card=10026, attack=2, hp=2, max_hp=2, ready=True)
    foe.board.add(id=12, card=10043, attack=1, hp=2, max_hp=2)
    v.phase, v.turn = 'main', 8
    await step([p.Command(kind=p.PLAY, target=2), p.Command(kind=p.PLAY, target=12), p.Command(kind=p.PLAY, source=1)])
    v.phase, v.skill = 'discover', 10018
    await step([p.Command(kind=p.CHOOSE, target=i, request=101) for i in (10001,10024,10003)], 1)
    v.phase, v.skill = 'option', 10024
    v.option_labels.extend(['攻击 +3','生命 +3'])
    await step([p.Command(kind=p.CHOOSE, target=i, request=102) for i in (1,2)], 1)
    v.phase = 'target'
    await step([p.Command(kind=p.CHOOSE, target=11, request=103)])
    v.phase = 'main'
    await step([p.Command(kind=p.ATTACK, source=11, target=12)])
    v.events.add(type='attack', source=11, target=12)
    v.events.add(type='damage', target=12, value=2)
    v.events.add(type='death', source=12, value=10043)
    del foe.board[:]
    await step([p.Command(kind=p.END)])
    v.phase, v.winner = 'over', 0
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
            game = await asyncio.create_subprocess_exec(args.godot, '--path', str(ROOT/'client'),
                '--resolution', args.resolution, '--script', str(Path(__file__).with_suffix('.gd').resolve()),
                '--', '--server=' + url, env=env, creationflags=0x08000000 if os.name == 'nt' else 0)
            try:
                rc = await asyncio.wait_for(game.wait(), timeout=30)
                assert rc == 0, rc
                await asyncio.wait_for(done.wait(), timeout=1)
            finally:
                if game.returncode is None:
                    game.kill()
                    await game.wait()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('godot')
    parser.add_argument('--resolution', choices=['1280x720','1600x900','1920x1080'], default='1280x720')
    parser.add_argument('--screens', action='store_true')
    asyncio.run(run(parser.parse_args()))
