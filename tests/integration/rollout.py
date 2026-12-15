"""Exercise real coexisting content versions, rollback and replay on a private server."""
import argparse
import asyncio
import json
import shutil
import socket
import subprocess
import tempfile
from pathlib import Path

from network import ROOT, open_socket, p, join, read, send


def prepare(run):
    for name in ('config', 'scripts'):
        shutil.copytree(ROOT / 'content' / name, run / name)
        shutil.copytree(ROOT / 'content' / name, run / 'next' / name)
    path = run / 'next/config/rules.json'
    data = json.loads(path.read_text(encoding='utf8'))
    power = next(c for c in data['extras'] if c['id'] == 9102)
    power.update(value=2, text='测试版：造成 3 点伤害', script='hit')
    path.write_text(json.dumps(data), encoding='utf8')
    (run / 'next/scripts/hit.lua').write_text(
        'return {resolve=function(ctx,p) ctx:damage(ctx.target,p.value+1) end}', encoding='utf8')


async def exercise(url, run, simulator):
    async def match():
        a, b = await open_socket(url), await open_socket(url)
        host = await join(a, p.CREATE, 2)
        guest = await join(b, p.JOIN, 2, host.room)
        current = await read(a)
        assert current.content == host.content == guest.content
        return (a, b), [current, guest]

    async def switch(path):
        temp = run / 'default.tmp'
        temp.write_text(path+'\n', encoding='utf8')
        temp.replace(run / 'content.current')
        await asyncio.sleep(2.35)
        return await match()

    original = await match()
    patched = await switch('next')
    reverted = await switch('.')
    old, new = original[1][0].content, patched[1][0].content
    assert old == reverted[1][0].content != new
    for (a, b), states in (original, patched, reverted):
        content = states[0].content
        for move in [p.KEEP, p.KEEP, p.END, p.END, p.POWER, p.CONCEDE]:
            side = states[0].view.actor
            r = states[side]
            cmd = p.Command(kind=move)
            if move == p.POWER:
                cmd.target = 2-side
            await send((a, b)[side], op=p.ACT, seq=r.ack+1, version=r.view.version, command=cmd)
            states = [await read(a), await read(b)]
            assert all(s.content == content for s in states)
            if move == p.POWER:
                damage = 30-states[0].view.players[1-side].hp
                assert damage == (3 if content == new else 1)
        assert states[0].view.phase == 'over'
        await a.close()
        await b.close()
        root = 'next' if content == new else '.'
        for _ in range(100):
            files = list((run / 'replays').glob(states[0].room+'-*.json'))
            if files and files[0].read_bytes().endswith(b'\n'):
                break
            await asyncio.sleep(.05)
        check = subprocess.run([simulator, 'replay', files[0], '-1', files[0].with_suffix('.bin'), root],
                               cwd=run, text=True, capture_output=True, check=True)
        print(content, 'damage', damage, check.stdout.splitlines()[-1])
        if root == 'next':
            bad = subprocess.run([simulator, 'replay', files[0]], cwd=run, capture_output=True)
            assert bad.returncode and b'requires bundle' in bad.stderr


async def run(binary_dir):
    run = Path(tempfile.mkdtemp(prefix='rollout-', dir=ROOT / 'out'))
    print('evidence:', run)
    prepare(run)
    with socket.socket() as probe:
        probe.bind(('127.0.0.1', 0))
        port = probe.getsockname()[1]
    suffix = '.exe' if (binary_dir / 'ember_server.exe').exists() else ''
    with (run / 'service.log').open('wb') as log:
        server = subprocess.Popen([binary_dir / ('ember_server'+suffix), '--port', str(port), '--metrics', '0'],
                                  cwd=run, stdout=log, stderr=log)
        try:
            url = f'ws://127.0.0.1:{port}'
            for _ in range(100):
                if server.poll() is not None:
                    raise RuntimeError('private server failed to start')
                try:
                    ws = await open_socket(url)
                    await ws.close()
                    break
                except OSError:
                    await asyncio.sleep(.05)
            await exercise(url, run, binary_dir / ('ember_sim'+suffix))
        finally:
            server.terminate()
            server.wait(timeout=10)


if __name__ == '__main__':
    cli = argparse.ArgumentParser()
    cli.add_argument('--bin', type=Path, default=ROOT / 'out/win')
    asyncio.run(run(cli.parse_args().bin.resolve()))
