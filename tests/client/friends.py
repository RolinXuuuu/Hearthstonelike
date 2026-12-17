"""Two desktop clients, two new accounts and one controlled disconnect on loopback."""
import argparse
import asyncio
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from websockets.asyncio.server import serve

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tests/integration'))
from network import open_socket, p
from player import port


class Match:
    def __init__(self, url, folder, factions):
        self.url = url
        self.folder = folder
        self.factions = factions
        self.snapshot = None
        self.resumed = False
        self.offline = False
        self.credential = ''
        self.powers = set()
        self.final = {}
        self.errors = []

    async def relay(self, game):
        server = await open_socket(self.url)
        try:
            first = await game.recv()
            req = p.Request.FromString(first)
            assert req.protocol == p.PROTOCOL_VERSION_CURRENT and req.account and req.op in (p.CREATE, p.JOIN, p.RESUME)
            seat = int(req.op != p.CREATE)
            if req.op == p.RESUME:
                assert self.credential and req.token == self.credential and not self.resumed
            else:
                assert req.ticket and not req.deck
            await server.send(first)

            async def commands():
                async for message in game:
                    await server.send(message)

            async def replies():
                async for message in server:
                    reply = p.Reply.FromString(message)
                    assert reply.error in ('', 'STALE'), reply.error
                    if reply.HasField('view'):
                        v = reply.view
                        other = v.players[1-seat]
                        own = v.players[seat]
                        assert v.side == seat and not other.hand and not other.secrets
                        assert len(own.hand) == own.hand_count and own.faction == self.factions[seat]
                        if own.power_used:
                            self.powers.add(seat)
                        if not seat and not other.connected:
                            self.offline = True
                        if seat and reply.token:
                            if req.op == p.RESUME:
                                assert self.offline and self.credential != reply.token
                                assert self.snapshot == (v.version, reply.ack, own, other)
                                self.resumed = True
                                (self.folder/'reconnected').touch()
                            self.credential = reply.token
                        if v.phase == p.VIEW_PHASE_OVER:
                            self.final[seat] = (v.winner, v.version, tuple(player.hp for player in v.players))
                    await game.send(message)
                    if seat and self.snapshot is None and reply.HasField('view') and reply.view.phase == p.VIEW_PHASE_MAIN:
                        self.snapshot = (v.version, reply.ack, own, other)
                        await server.close()
                        await game.close()
                        return

            tasks = [asyncio.create_task(commands()), asyncio.create_task(replies())]
            try:
                done, _ = await asyncio.wait(tasks, return_when=asyncio.FIRST_COMPLETED)
                for task in done:
                    task.result()
            finally:
                for task in tasks:
                    task.cancel()
                await asyncio.gather(*tasks, return_exceptions=True)
        except Exception as exc:
            self.errors.append(exc)
            raise
        finally:
            await server.close()


async def run(godot, lethal, binary, report, headless=False):
    report.mkdir(parents=True,exist_ok=True)
    print('Desktop PvP:', report, flush=True)
    game_port, player_port = port(), port()
    url = f'ws://127.0.0.1:{game_port}'
    factions = [2, 3] if lethal else [1, 2]
    match = Match(url, report, factions)
    addr = f'127.0.0.1:{player_port}'
    suffix = '.exe' if os.name == 'nt' else ''
    flags = subprocess.CREATE_NO_WINDOW if os.name == 'nt' else 0
    with tempfile.TemporaryDirectory() as temp, (report/'services.log').open('wb') as log:
        folder = Path(temp)
        for name in ('config', 'scripts'):
            shutil.copytree(ROOT/'content'/name, folder/name)
        processes = []
        try:
            async def start(*args, env=None):
                child = await asyncio.create_subprocess_exec(*args, env=env, cwd=folder, creationflags=flags,
                                                             stdout=log, stderr=log)
                processes.append(child)
                return child

            await start(binary/('ember_player'+suffix), '--listen', addr)
            await start(binary/('ember_server'+suffix), '--port', str(game_port), '--metrics', '0',
                        '--replays', str(report/'replays'))
            async with serve(match.relay, '127.0.0.1', 0, compression=None) as proxy:
                local = proxy.sockets[0].getsockname()[1]
                clients = []
                for seat in range(2):
                    home = folder/str(seat)
                    home.mkdir()
                    env = dict(os.environ, APPDATA=str(home), XDG_DATA_HOME=str(home),
                               FRIEND_DIR=str(report), FRIEND_SEAT=str(seat), FRIEND_LETHAL=str(int(lethal)))
                    display = ['--headless'] if headless else []
                    clients.append(await start(godot, *display, '--verbose', '--path', ROOT/'client', '--resolution', '1600x900',
                        '--log-file', report/f'{seat}.log', '--script', Path(__file__).with_suffix('.gd').resolve(),
                        '--', f'--server=ws://127.0.0.1:{local}', f'--player=http://{addr}', env=env))
                exits = await asyncio.wait_for(asyncio.gather(*(c.wait() for c in clients)), 150 if lethal else 70)
                (report/'exits.json').write_text(json.dumps(exits), 'utf-8')
                print('Client exit codes:', exits, flush=True)
            if match.errors:
                raise match.errors[0]
            for seat, code in enumerate(exits):
                text = (report/f'{seat}.log').read_text('utf-8')
                assert code == 0 and 'ERROR:' not in text and 'PASS friends' in text, text[-1600:]
                print(next(line for line in text.splitlines() if 'PASS friends' in line))
            combined = (report/'services.log').read_text('utf-8', errors='replace')
            assert 'ERROR:' not in combined and 'leaked at exit' not in combined, 'Check services.log for exit errors'
            assert match.resumed and match.powers == {0, 1}
            assert match.final[0] == match.final[1], match.final
            winner, steps, hp = match.final[0]
            replay, = (report/'replays').glob('*.json')
            data = json.loads(replay.read_text('utf-8'))
            assert data['factions'] == factions and len(data['steps']) == steps
            unexpected = [(i, row[:7]) for i, row in enumerate(data['steps'], 1)
                          if row[1] not in (p.KEEP, p.POWER, p.END, p.CONCEDE)]
            assert not unexpected, f'Unexpected inputs in power-only match: {unexpected}'
            if lethal:
                # The hunter needs 15 shots. The mage acts either 14 or 15 times depending on initiative.
                assert winner == 1 and (steps, hp) in ((61, (0, 16)), (63, (0, 15))), match.final
            else:
                assert winner == 0 and steps == 9, match.final
            result = subprocess.check_output([binary/('ember_sim'+suffix), 'replay', replay], cwd=ROOT,
                                             creationflags=flags, text=True)
            assert f'verified steps={steps} winner={winner}' in result, result
            (report/'verified.log').write_text(result, 'utf-8')
            print(result)
        finally:
            for child in processes:
                if child.returncode is None:
                    child.terminate()
                await child.wait()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('godot')
    parser.add_argument('--lethal', action='store_true')
    parser.add_argument('--headless', action='store_true')
    parser.add_argument('--bin', type=Path, default=ROOT/'out/win')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix='friends-') as temp:
        report = args.report or (Path(temp) if args.headless else Path(tempfile.mkdtemp(dir=ROOT/'out',prefix='friends-')))
        asyncio.run(run(args.godot, args.lethal, args.bin.resolve(), report.resolve(), args.headless))
