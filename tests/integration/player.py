"""Exercise the Go player service, C++ rooms and optional Godot desktop in isolation."""
import argparse
import asyncio
import hashlib
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import tempfile
import urllib.request

from network import ROOT, ROSTER, open_socket, read, p, smoke, expect_denied


def port():
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        return sock.getsockname()[1]


async def exercise(url, call, stop, restart, directory):
    def register(name):
        return call('/register', {'username':name, 'password':'test-player-pass'})

    alice, bob, third = map(register, ['PlayerOne', 'PlayerTwo', 'PlayerThree'])
    a, b = alice['token'], bob['token']
    profile = alice['profile']
    assert len(profile['prices']) == 673 and set(profile['prices'].values()) == {0}
    assert profile['owned'] == {str(c['id']):c['limit'] for c in ROSTER['cards']} and profile['gold'] == 0
    assert [d['cards'] for d in profile['decks']] == [h['deck'] for h in ROSTER['classes']]
    order = {'cardId':1001147, 'target':1}
    for _ in range(2):
        updated = call('/shop/purchases', order, a)
        assert updated['owned']['1001147'] == 1 and updated['gold'] == 0
    assert call('/me', token=b)['owned'] == profile['owned']
    cards = call('/shop/purchases', {'allFree':True}, a)['owned']
    assert len(cards) == 673 and sum(cards.values()) == 1262
    custom = profile['decks'][0]
    custom['cards'][0] = 1000216
    custom['name'] = '远航'
    deck = call('/me/decks', custom, a)['decks'][-1]

    def ticket(token, op, room=''):
        d = deck if token == a else bob['profile']['decks'][1]
        return call('/match-tickets', {'deckId':d['id'], 'revision':d['revision'], 'op':op, 'room':room}, token)['ticket']

    async def send(ws, **kw):
        await ws.send(p.Request(protocol=2, **kw).SerializeToString())

    async def enter(op, credential, room='', error='', **extra):
        ws = await open_socket(url)
        await send(ws, op=op, ticket=credential, room=room, **extra)
        reply = await read(ws, error)
        if error:
            assert not reply.token
            await ws.close()
        return ws, reply

    await enter(p.BOT, '0'*64, error='TICKET')
    await enter(p.CREATE, ticket(a, p.BOT), error='TICKET')
    await enter(p.BOT, ticket(a, p.BOT), faction=1, deck=custom['cards'], error='TICKET')
    first = ticket(a, p.CREATE)
    ws1, host = await enter(p.CREATE, first)
    await enter(p.CREATE, first, error='TICKET')
    await expect_denied(url, 'ROOM_MODE', op=p.JOIN, room=host.room, faction=1, deck=custom['cards'])
    await enter(p.JOIN, ticket(a,p.JOIN,host.room), host.room, 'SELF_JOIN')
    # A failed redemption must leave the guest seat available for the next valid ticket.
    for invalid in ('expired', 'broken', 'invalid-deck'):
        credential = ticket(b, p.JOIN, host.room)
        path = directory/'player-exchange'/'tickets'/(hashlib.sha256(credential.encode()).hexdigest()+'.json')
        snapshot = json.loads(path.read_text(encoding='utf8'))
        if invalid == 'expired':
            snapshot['expires'] = 1
        elif invalid == 'invalid-deck':
            snapshot['deck']['cards'] = []
        path.write_text('{' if invalid == 'broken' else json.dumps(snapshot), encoding='utf8')
        await enter(p.JOIN, credential, host.room, 'DECK' if invalid == 'invalid-deck' else 'TICKET')
        assert not path.exists() and not path.with_suffix('.used').exists()
    ws2, guest = await enter(p.JOIN, ticket(b,p.JOIN,host.room), host.room)
    assert guest.view.side == 1 and (await read(ws1)).view.side == 0
    await ws1.close()
    assert not (await read(ws2)).view.players[0].connected
    ws1 = await open_socket(url)
    await send(ws1, op=p.RESUME, room=host.room, token=host.token)
    assert (await read(ws1)).token != host.token
    await read(ws2)
    stop()
    # Block the first result write in this isolated exchange, then let the retry succeed.
    folder = directory/'player-exchange'/'results'
    parked = folder.with_name('results-paused')
    folder.rename(parked)
    folder.touch()
    await send(ws2, op=p.ACT, seq=1, version=0, command=p.Command(kind=p.CONCEDE))
    final = asyncio.create_task(read(ws1))
    done, _ = await asyncio.wait({final}, timeout=.4)
    assert not done, 'final view sent before publishing the result'
    folder.unlink()
    parked.rename(folder)
    assert (await asyncio.wait_for(final, 6)).view.winner == (await read(ws2)).view.winner == 0
    await ws1.close()
    await ws2.close()
    result, = folder.glob('*.json')
    assert not list(folder.glob('*.tmp'))
    shutil.copyfile(result, folder/'redelivery.json')
    await restart()
    login = call('/login', {'username':'playerone','password':'test-player-pass'})
    assert login['profile']['decks'][-1] == deck and login['profile']['owned'] == cards
    def history(token):
        return call('/me/matches', token=token)['items']
    win, = history(a)
    loss, = history(b)
    assert win['id'] == loss['id'] and win['outcome']=='win' and loss['outcome']=='loss'
    assert win['deck']=='远航' and win['opponent']=='PlayerTwo' and win['reason']=='concede'
    assert not history(third['token']) and not list(folder.glob('*.json'))
    bot, state = await enter(p.BOT, ticket(a, p.BOT))
    assert state.training
    for _ in range(600):
        if state.view.phase=='over':
            break
        if state.view.legal:
            await asyncio.sleep(.025)
            await send(bot,op=p.ACT,seq=state.ack+1,version=state.view.version,command=state.view.legal[0])
        state = await read(bot)
    assert state.view.phase=='over'
    await bot.close()
    assert len(history(a))==2 and sum(not row['opponent'] for row in history(a))==1
    assert len(history(b))==1
    print('Accounts, purchases, V2 tickets, reconnect, write retry, outage recovery, duplicate delivery and AI match passed.')


async def run(args):
    with tempfile.TemporaryDirectory() as td:
        directory = Path(td)
        for name in ('config','scripts'):
            shutil.copytree(ROOT/'content'/name, directory/name)
        game_port, player_port = port(), port()
        url = f'ws://127.0.0.1:{game_port}'
        addr = f'127.0.0.1:{player_port}'
        api = 'http://'+addr
        client = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        def call(path, data=None, token=''):
            headers = {'Content-Type':'application/json', 'Authorization':'Bearer '+token}
            req = urllib.request.Request(api+'/v1'+path, None if data is None else json.dumps(data).encode(), headers)
            with client.open(req,timeout=5) as response:
                return json.load(response)

        suffix = '.exe' if os.name=='nt' else ''
        def start(name,*opts):
            return subprocess.Popen([args.bin.resolve()/('ember_'+name+suffix),*opts], cwd=directory)

        player = None
        def stop():
            if player and player.poll() is None:
                player.terminate()
                player.wait(timeout=10)

        async def restart():
            nonlocal player
            player = start('player','--listen',addr)
            for _ in range(80):
                if player.poll() is not None or game.poll() is not None:
                    raise RuntimeError('test services exited')
                try:
                    with client.open(api+'/healthz',timeout=1) as response:
                        assert json.load(response)=='ember_player'
                    ws = await open_socket(url)
                    await ws.close()
                    return
                except OSError:
                    await asyncio.sleep(.05)
            raise RuntimeError('startup timeout')

        game = start('server','--port',str(game_port),'--metrics','0')
        try:
            await restart()
            await exercise(url, call, stop, restart, directory)
            if args.local:
                await smoke(url)
            if args.godot:
                env = dict(os.environ, APPDATA=td, XDG_DATA_HOME=td, EMBER_PLAYER_TEST='1')
                if args.screens:
                    env['EMBER_SCREENSHOTS']=str(ROOT/'out')
                subprocess.run([args.godot,'--path',ROOT/'client','--resolution','1280x720',
                    '--script',ROOT/'tests/client/desktop.gd','--','--server='+url,'--player='+api],
                    env=env,check=True,timeout=48,creationflags=0x08000000 if os.name=='nt' else 0)
        finally:
            stop()
            game.terminate()
            game.wait(timeout=10)


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--bin',type=Path,default=ROOT/'out/win')
    parser.add_argument('--local',action='store_true')
    parser.add_argument('--godot')
    parser.add_argument('--screens',action='store_true')
    asyncio.run(run(parser.parse_args()))
