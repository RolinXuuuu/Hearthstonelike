"""Exercise account deck editing and two fresh bot admissions with the real desktop."""
import argparse
import asyncio
import base64
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

from websockets.asyncio.server import serve

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tests/integration'))
from network import open_socket, p, PRESETS
from player import port


async def run(args):
    rounds = args.cycles or 2
    report = args.report.resolve()
    report.mkdir(parents=True,exist_ok=True)
    print('Workshop:', report, flush=True)
    tickets, rooms, finished, errors = set(), set(), set(), []
    addr = f'127.0.0.1:{port()}'
    game_port = port()
    binary = args.bin.resolve()
    flags = subprocess.CREATE_NO_WINDOW if os.name == 'nt' else 0
    suffix = '.exe' if os.name == 'nt' else ''

    async def relay(game):
        server = await open_socket(f'ws://127.0.0.1:{game_port}')
        async def send():
            async for message in game:
                await server.send(message)
        async def receive():
            async for message in server:
                reply = p.Reply.FromString(message)
                assert not reply.error and reply.training, reply.error
                view = reply.view
                if reply.token:
                    assert reply.room and reply.room not in rooms and view.phase == p.VIEW_PHASE_MULLIGAN
                    assert not reply.ack and not view.version and view.players[view.side].faction == 1
                    rooms.add(reply.room)
                if view.phase == p.VIEW_PHASE_OVER:
                    assert reply.room in rooms and reply.room not in finished
                    finished.add(reply.room)
                await game.send(message)
        try:
            first = await game.recv()
            req = p.Request.FromString(first)
            assert req.protocol == p.PROTOCOL_VERSION_CURRENT and req.account and req.op == p.BOT and not req.deck and not req.token
            assert req.ticket and req.ticket not in tickets
            tickets.add(req.ticket)
            await server.send(first)
            jobs = [asyncio.create_task(send()), asyncio.create_task(receive())]
            done, pending = await asyncio.wait(jobs, return_when=asyncio.FIRST_COMPLETED)
            for job in pending:
                job.cancel()
            await asyncio.gather(*pending, return_exceptions=True)
            for job in done:
                job.result()
        except Exception as exc:
            errors.append(exc)
            raise
        finally:
            await server.close()

    data = struct.pack('<BB30i', 1, 30, *PRESETS[1])
    sample = 'HL1-' + base64.b64encode(data+hashlib.sha256(data).digest()[:6]).decode()
    with tempfile.TemporaryDirectory() as temp, (report/'run.log').open('wb') as log:
        folder = Path(temp)
        for name in ('config', 'scripts'):
            shutil.copytree(ROOT/'content'/name, folder/name)
        processes = []
        async def start(*cmd, env=None):
            proc = await asyncio.create_subprocess_exec(*cmd, cwd=folder, env=env, creationflags=flags, stdout=log, stderr=log)
            processes.append(proc)
            return proc
        try:
            await start(binary/('ember_player'+suffix), '--listen', addr)
            await start(binary/('ember_server'+suffix), '--port', str(game_port), '--metrics', '0', '--replays', str(report/'replays'))
            async with serve(relay, '127.0.0.1', 0, compression=None) as proxy:
                local = proxy.sockets[0].getsockname()[1]
                env = dict(os.environ, APPDATA=temp, XDG_DATA_HOME=temp, DECK_SAMPLE=sample, WORKSHOP_DIR=str(report),
                           WORKSHOP_CYCLES=str(args.cycles))
                movie = ['--write-movie', str(report/'workshop.avi'), '--fixed-fps', '30'] if args.record else []
                display = ['--headless'] if args.headless else []
                client = await start(args.godot, *display, *movie, '--path', ROOT/'client', '--resolution', args.resolution,
                    '--log-file', report/'client.log', '--script', Path(__file__).with_suffix('.gd').resolve(),
                    '--', f'--server=ws://127.0.0.1:{local}', f'--player=http://{addr}', env=env)
                status = await asyncio.wait_for(client.wait(), 120 + 15 * args.cycles)
            text = (report/'client.log').read_text('utf-8')
            assert not errors, errors
            assert not status and 'ERROR:' not in text and 'PASS workshop' in text, text[-1200:]
            assert len(rooms) == len(tickets) == rounds and rooms == finished, rooms
            files = list((report/'replays').glob('*.json'))
            assert len(files) == rounds
            evidence = [f'PASS {rounds} unique tickets, rooms {sorted(rooms)}']
            if args.cycles:
                counts = [line for line in text.splitlines() if line.startswith('Home bindings ')]
                assert len(counts) == rounds+1 and len(set(counts)) == 1, counts
                evidence.append(f'PASS {rounds} home cycles, {counts[0]}')
            for replay in files:
                info = json.loads(replay.read_text('utf-8'))
                assert info['factions'][0] == 1
                result = subprocess.check_output([binary/('ember_sim'+suffix),'replay',replay],cwd=ROOT,creationflags=flags,text=True)
                assert f"verified steps={len(info['steps'])} winner=1" in result, result
                evidence.append(result.strip())
            print(*evidence, sep='\n')
            (report/'verified.log').write_text('\n'.join(evidence)+'\n','utf-8')
        finally:
            for proc in processes:
                if proc.returncode is None:
                    proc.terminate()
                await proc.wait()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('godot')
    parser.add_argument('--resolution', default='1920x1080')
    parser.add_argument('--record', action='store_true')
    parser.add_argument('--bin', type=Path, default=ROOT/'out/win')
    parser.add_argument('--report', type=Path)
    parser.add_argument('--headless', action='store_true')
    parser.add_argument('--cycles', type=int, default=0,
                        help='return home after every battle and verify button cleanup, default runs one rematch')
    args = parser.parse_args()
    if args.cycles < 0:
        parser.error('--cycles cannot be negative')
    if args.headless and args.record:
        parser.error('Recording needs a display')
    with tempfile.TemporaryDirectory(prefix='workshop-') as temp:
        if not args.report:
            args.report = Path(temp) if args.headless else Path(tempfile.mkdtemp(dir=ROOT/'out',prefix='bindery-'+args.resolution+'-'))
        asyncio.run(run(args))
