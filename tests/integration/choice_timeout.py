"""Rejoin a private selection, let the fast turn expire and verify its replay."""
import argparse
import asyncio
import json
import os
import shutil
import subprocess
import tempfile
from pathlib import Path

from network import ROOT, open_socket, p, read, send
from player import port


# Every card except Nozdormu opens a prompt on an empty board. Both seats use
# legal decks so the server can choose its normal random seed and initiative.
FAST = 1066870
DECK = [FAST, 1111464] + 2 * [1113109, 1103663, 1076289, 1069593, 1131356, 1112923, 1102657,
                             1109165, 1000095, 1117037, 1129216, 1001035, 1000920, 1000692]


async def play(url, sockets):
    a, b = sockets
    await send(a, op=p.CREATE, faction=9, deck=DECK)
    host = await read(a)
    await send(b, op=p.JOIN, room=host.room, faction=9, deck=DECK)
    states = [await read(a), await read(b)]
    tokens = [host.token, states[1].token]
    assert states[0].view.remaining_ms > 15000

    async def advance(cmd=None):
        side = states[0].view.actor
        previous = states[side]
        if cmd is not None:
            await send(sockets[side], op=p.ACT, version=previous.view.version, seq=previous.ack+1, command=cmd)
        states[:] = [await read(ws) for ws in sockets]
        assert all(r.view.version == previous.view.version+1 for r in states)
        assert states[side].ack == previous.ack + int(cmd is not None)

    for _ in range(2):
        await advance(p.Command(kind=p.KEEP))
    for _ in range(14):
        side = states[0].view.actor
        view = states[side].view
        assert 0 < view.remaining_ms <= 15000
        plays = [m for m in view.legal if m.kind == p.PLAY and view.players[side].hand[m.source].card in DECK
                 and view.players[side].hand[m.source].card != FAST]
        if plays:
            await advance(plays[0])
            break
        await advance(p.Command(kind=p.END))
    else:
        raise AssertionError('No prompt card available by seven mana')

    def private(reply):
        v = reply.view
        assert v.phase == p.VIEW_PHASE_MAIN and not v.skill and not v.legal and not v.option_labels

    before = states[side]
    v = before.view
    assert v.phase in (p.VIEW_PHASE_DISCOVER, p.VIEW_PHASE_TARGET, p.VIEW_PHASE_OPTION) and v.skill and v.legal
    assert all(m.kind == p.CHOOSE and m.request for m in v.legal)
    private(states[1-side])
    await sockets[side].close()
    offline = await read(sockets[1-side])
    private(offline)
    assert not offline.view.players[side].connected
    sockets[side] = await open_socket(url)
    await send(sockets[side], op=p.RESUME, token=tokens[side], room=host.room)
    states[:] = [await read(ws) for ws in sockets]
    resumed = states[side]
    private(states[1-side])
    assert resumed.token and resumed.token != tokens[side] and resumed.ack == before.ack
    after = resumed.view
    assert (after.version, after.phase, after.skill, after.legal, after.option_labels, after.players) == (
        v.version, v.phase, v.skill, v.legal, v.option_labels, v.players)
    assert 0 < after.remaining_ms <= v.remaining_ms
    stale = p.Command()
    stale.CopyFrom(after.legal[0])
    stale.request += 1
    await send(sockets[side], op=p.ACT, version=after.version, seq=resumed.ack+1, command=stale)
    rejected = await read(sockets[side], 'ILLEGAL')
    assert rejected.view.version == after.version and rejected.view.legal == after.legal
    # The timer resolves every pending request before handing over the turn.
    choices = []
    while states[side].view.phase != p.VIEW_PHASE_MAIN:
        assert len(choices) < 6
        choices.append(states[side].view.legal[0])
        await advance()
        private(states[1-side])
    await advance()
    assert states[side].view.turn == v.turn+1 and states[0].view.actor == 1-side
    assert 0 < states[0].view.remaining_ms <= 15000
    await advance(p.Command(kind=p.CONCEDE))
    assert all(r.view.phase == p.VIEW_PHASE_OVER and r.view.winner == side for r in states)
    print('card', v.skill, 'phase', v.phase, 'choices', len(choices), 'remaining_ms', after.remaining_ms)
    return choices


async def run(binary):
    with tempfile.TemporaryDirectory(prefix='choice-') as td:
        await isolated(binary,Path(td))


async def isolated(binary,folder):
    for name in ('config', 'scripts'):
        shutil.copytree(ROOT/'content'/name, folder/name)
    suffix = '.exe' if os.name == 'nt' else ''
    local = port()
    url = f'ws://127.0.0.1:{local}'
    with (folder/'service.log').open('wb') as log:
        server = subprocess.Popen([binary/('ember_server'+suffix), '--port', str(local), '--metrics', '0',
                                   '--turn', '60', '--replays', 'replays'], cwd=folder, stdout=log, stderr=log)
        sockets = []
        try:
            for _ in range(100):
                try:
                    sockets.append(await open_socket(url))
                    break
                except OSError:
                    if server.poll() is not None:
                        raise RuntimeError('choice test server exited')
                    await asyncio.sleep(.05)
            assert sockets, 'server startup timeout'
            sockets.append(await open_socket(url))
            choices = await asyncio.wait_for(play(url, sockets), 30)
            for _ in range(100):
                files = list((folder/'replays').glob('*.json'))
                if files and files[0].read_bytes().endswith(b'\n'):
                    break
                await asyncio.sleep(.05)
            replay, = files
            steps = json.loads(replay.read_text('utf8'))['steps']
            timed = [step for step in steps if step[7] == 'timeout']
            assert [r[1] for r in timed] == [p.CHOOSE]*len(choices) + [p.END]
            assert [(r[3], r[4]) for r in timed[:-1]] == [(m.target, m.request) for m in choices]
            result = subprocess.check_output([binary/('ember_sim'+suffix), 'replay', replay], cwd=folder, text=True)
            assert f'verified steps={len(steps)} ' in result
            print(result)
        finally:
            for ws in sockets:
                await ws.close()
            server.terminate()
            server.wait(timeout=10)


if __name__ == '__main__':
    cli = argparse.ArgumentParser()
    cli.add_argument('--bin',type=Path,default=ROOT/'out/win')
    asyncio.run(run(cli.parse_args().bin.resolve()))
