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
    power.update(value=2, text='测试版：造成 3 点伤害', script='hit', effect='')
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

    async def current_is(expected):
        sockets, views = await match()
        assert views[0].content == expected
        for ws in sockets:
            await ws.close()

    original = await match()
    for bad in ('vendro','mana_gfit','incompatible','edition'):
        path = run / 'default.tmp'
        path.write_text(bad+'\n',encoding='utf8')
        path.replace(run/'content.current')
        await asyncio.sleep(2.35)
        await current_is(original[1][0].content)
    patched = await switch('next')
    for empty in (True, False):
        pointer = run/'content.current'
        if empty:
            pointer.write_text('', encoding='utf8')
        else:
            pointer.unlink()
        await asyncio.sleep(2.35)
        await current_is(patched[1][0].content)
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
        assert states[0].view.phase == p.VIEW_PHASE_OVER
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
        recorded=json.loads(files[0].read_text(encoding='utf8'))
        assert recorded['matchId']==states[0].match_id==states[1].match_id
        assert recorded['protocol']==p.PROTOCOL_VERSION_CURRENT
        assert all(len(step[8])==len(step[9])==64 for step in recorded['steps'])
        if root == 'next':
            mid=subprocess.run([simulator, 'replay', files[0], '3', run/'part.bin', root],
                               cwd=run, text=True, capture_output=True, check=True)
            assert 'verified steps=3 ' in mid.stdout and recorded['steps'][2][8] in mid.stdout
            for field, value, reason in (
                    ('engine','unknown','unsupported replay engine'), ('protocol',-1,'unsupported replay protocol'),
                    ('snapshot',-1,'unsupported snapshot format'), ('rosterVersion','old','requires roster old'),
                    ('content','missing','requires bundle missing')):
                broken=run/'bad-record.json'
                broken.write_text(json.dumps(dict(recorded,**{field:value})),encoding='utf8')
                rejected=subprocess.run([simulator,'replay',broken,'-1',run/'unused.bin',root],
                                        cwd=run,text=True,capture_output=True)
                assert rejected.returncode and reason in rejected.stderr, (field,rejected.stderr)
            assert not (run/'unused.bin').exists()
            bad = subprocess.run([simulator, 'replay', files[0]], cwd=run, capture_output=True)
            assert bad.returncode and b'requires bundle' in bad.stderr


async def run(binary_dir):
    with tempfile.TemporaryDirectory(prefix='rollout-') as td:
        await isolated(binary_dir,Path(td))


def reject_invalid_inputs(run, simulator):
    """Exercise the real loader even for manually edited post-export files."""
    candidate = run/'invalid'
    shutil.copytree(run/'scripts', candidate/'scripts')
    shutil.copytree(run/'config', candidate/'config')
    def refused(name, source, reason, folder='config'):
        target = candidate/folder/name
        target.write_text(source, encoding='utf8')
        result = subprocess.run([simulator,'fuzz','1','1'], cwd=candidate, capture_output=True, timeout=10)
        assert result.returncode and reason.encode() in result.stderr, (name,reason,result.stderr[-500:])
        shutil.copyfile(run/folder/name, target)

    def config(name):
        return json.loads((run/'config'/name).read_text('utf8'))

    for card, key, bad, reason in (
            (1000511,'outputs',{'summon':[9302]},'invalid equip outputs'),
            (1000511,'outputs',{'equip':[9302.5]},'invalid integer: outputs.equip'),
            (1000511,'outputs',{'equip':[9302 + 2**32]},'invalid integer: outputs.equip'),
            (1000511,'outputs',{'equip':[9001]},'invalid equipment'),
            (1000366,'outputs',{'summon':[1000383]},'invalid output'),
            (1000692,'outputs',{'transform':[9330,9331]},'invalid transform outputs'),
            (1069637,'replacementPower',0,'invalid power replacement'),
            (1069637,'replacementPower',9305,'invalid power reference'),
            (1102657,'pools',[[1000401,9001],[1000401,1000401]],'invalid pool card'),
            (1103654,'pools',[],'invalid pools'),
            (1000069,'value',9203,'invalid ability parameter'),
            (1116713,'count',3,'invalid ability parameter'),
            (1116713,'outputs',{'summon':[9226,9227]},'invalid summon outputs'),
            (1000559,'outputs',{'enemy':[1000383]},'invalid output'),
            (1000511,'cost',1.25,'invalid integer: cost'),
            (1000511,'count',2**32+1,'invalid integer: count')):
        data = config('cards.json')
        next(c for c in data if c['id']==card)[key] = bad
        refused('cards.json', json.dumps(data), reason)
    for remove in (True,False):
        rules = config('rules.json')
        if remove:
            del next(c for c in rules['extras'] if c.get('role')=='recruit')['role']
        else:
            next(c for c in rules['extras'] if c['kind']=='unit' and 'role' not in c)['role']='recruit'
        refused('rules.json', json.dumps(rules), 'missing required token role' if remove else 'invalid token role')
    roster = config('roster.json')
    roster['cards'][0]['limit'] += .25
    refused('roster.json', json.dumps(roster), 'invalid integer: limit')
    refused('roster.json', '{"classes":[],"classes":[],"cards":[]}', 'duplicate content key: classes')
    refused('hit.lua', 'return {resolve=function(ctx,p) ctx:mechanic() end}',
            'unregistered native handler: hit/', 'scripts')
    print('Rejected 21 malformed post-export fixtures before room creation.')


async def isolated(binary_dir, run):
    prepare(run)
    for name, card in [('vendro',1130822), ('mana_gfit',1000466), ('incompatible',1000012), ('edition',1000012)]:
        folder = run/name
        shutil.copytree(run/'config',folder/'config')
        shutil.copytree(run/'scripts',folder/'scripts')
        if name == 'incompatible':
            file = folder/'config/roster.json'
            data = json.loads(file.read_text('utf8'))
            next(c for c in data['cards'] if c['id']==card)['limit']=1
        else:
            file = folder/'config/cards.json'
            data = json.loads(file.read_text('utf8'))
            row=next(c for c in data if c['id']==card)
            if name == 'edition':
                row['races']=['DRAGON']
            else:
                row['effect']=name
        file.write_text(json.dumps(data),encoding='utf8')
    with socket.socket() as probe:
        probe.bind(('127.0.0.1', 0))
        port = probe.getsockname()[1]
    suffix = '.exe' if (binary_dir / 'ember_server.exe').exists() else ''
    reject_invalid_inputs(run, binary_dir / ('ember_sim'+suffix))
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
    log = (run / 'service.log').read_text(encoding='utf8',errors='replace')
    for expected in ('card=1130822', 'vendro', 'card=1000466', 'mana_gfit', 'ROSTER_MISMATCH', 'CATALOGUE_MISMATCH'):
        assert expected in log, (expected,log)
    print('Rejected malformed delayed effects and incompatible roster, retained version on pointer failure.')


if __name__ == '__main__':
    cli = argparse.ArgumentParser()
    cli.add_argument('--bin', type=Path, default=ROOT / 'out/win')
    asyncio.run(run(cli.parse_args().bin.resolve()))
