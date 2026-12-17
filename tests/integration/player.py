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

from network import ROOT, ROSTER, ROSTER_VERSION, CATALOGUE_VERSION, open_socket, read, p, smoke, expect_denied


def port():
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        return sock.getsockname()[1]


async def eventually(test, description, seconds=10):
    deadline = asyncio.get_running_loop().time()+seconds
    while asyncio.get_running_loop().time() < deadline:
        if test():
            return
        await asyncio.sleep(.1)
    raise AssertionError(description)


async def exercise(url, call, stop, restart, restart_game, directory, metrics):
    def register(name):
        return call('/register', {'username':name, 'password':'test-player-pass'})

    alice, bob, third = map(register, ['PlayerOne', 'PlayerTwo', 'PlayerThree'])
    a, b = alice['token'], bob['token']
    profile = alice['profile']
    assert profile['rosterVersion']==ROSTER_VERSION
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
        return call('/match-tickets', {'rosterVersion':ROSTER_VERSION, 'deckId':d['id'], 'revision':d['revision'], 'op':op, 'room':room}, token)['ticket']

    async def send(ws, **kw):
        kw.setdefault('roster_version', ROSTER_VERSION)
        kw.setdefault('catalogue_version', CATALOGUE_VERSION)
        await ws.send(p.Request(protocol=p.PROTOCOL_VERSION_CURRENT, account=True, **kw).SerializeToString())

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
    await enter(p.CREATE, ticket(a,p.CREATE),error='ROSTER_MISMATCH',roster_version='outdated')
    await enter(p.CREATE, ticket(a,p.CREATE),error='CATALOGUE_MISMATCH',catalogue_version='outdated')
    first = ticket(a, p.CREATE)
    ws1, host = await enter(p.CREATE, first)
    await enter(p.CREATE, first, error='TICKET')
    await expect_denied(url, 'ROOM_MODE', op=p.JOIN, room=host.room, faction=1, deck=custom['cards'])
    await enter(p.JOIN, ticket(a,p.JOIN,host.room), host.room, 'SELF_JOIN')
    # A failed redemption must leave the guest seat available for the next valid ticket.
    for invalid in ('expired', 'broken', 'invalid-deck', 'old-roster'):
        credential = ticket(b, p.JOIN, host.room)
        path = directory/'player-exchange'/'tickets'/(hashlib.sha256(credential.encode()).hexdigest()+'.json')
        snapshot = json.loads(path.read_text(encoding='utf8'))
        if invalid == 'expired':
            snapshot['expires'] = 1
        elif invalid == 'old-roster':
            snapshot['rosterVersion'] = 'old'
        elif invalid == 'invalid-deck':
            snapshot['deck']['cards'] = []
        path.write_text('{' if invalid == 'broken' else json.dumps(snapshot), encoding='utf8')
        await enter(p.JOIN, credential, host.room, {'old-roster':'ROSTER_MISMATCH', 'invalid-deck':'DECK'}.get(invalid,'TICKET'))
        assert not path.exists() and not path.with_suffix('.used').exists()
    # Two valid tickets race for the one guest seat. Lost or late callbacks
    # must never publish a second welcome or replace an admitted peer.
    async def compete(credential):
        ws=await open_socket(url)
        await send(ws,op=p.JOIN,ticket=credential,room=host.room)
        reply=p.Reply.FromString(await asyncio.wait_for(ws.recv(),6))
        return ws,reply
    entrants=await asyncio.gather(*(compete(ticket(b,p.JOIN,host.room)) for _ in range(2)))
    (ws2,guest), = [(ws,r) for ws,r in entrants if not r.error]
    (loser,denied), = [(ws,r) for ws,r in entrants if r.error=='ROOM_BUSY']
    assert not denied.token and not denied.HasField('view')
    await loser.close()
    assert guest.view.side == 1 and (await read(ws1)).view.side == 0
    await ws1.close()
    assert not (await read(ws2)).view.players[0].connected
    ws1 = await open_socket(url)
    await send(ws1, op=p.RESUME, room=host.room, token=host.token)
    restored = await read(ws1)
    assert restored.token != host.token
    await read(ws2)
    stop()
    # Two independent faults. A local failure freezes the terminal state without
    # confirming it. A shared-directory failure delays only remote delivery.
    local = directory/'match-outbox'
    folder = directory/'player-exchange'/'results'
    local.mkdir(exist_ok=True)
    for path in (folder,local):
        path.rename(path.with_suffix('.parked'))
        path.touch()

    async def resume(token, error=''):
        ws = await open_socket(url)
        await send(ws, op=p.RESUME, room=host.room, token=token)
        reply = await read(ws, error)
        if error:
            await ws.close()
        else:
            assert reply.token and reply.token != token
        return ws, reply

    action = dict(op=p.ACT, seq=1, version=0, command=p.Command(kind=p.CONCEDE))
    await send(ws2, **action)
    match = guest.match_id
    assert len(match)==64 and match==restored.match_id
    def frozen(r, pending=True):
        assert r.match_id==match and r.view.version==1 and r.ack==r.view.side
        assert not r.view.legal and not r.view.remaining_ms
        if pending:
            assert r.settlement==p.PENDING and r.view.phase==p.VIEW_PHASE_SETTLING and r.view.winner==-1
        else:
            assert r.settlement==p.STORED and r.view.phase==p.VIEW_PHASE_OVER and r.view.winner==0
    frozen(await read(ws1))
    frozen(await read(ws2))
    await ws2.close()
    await asyncio.sleep(12)  # longer than both --grace and --retain in this test
    blocked=metrics()
    assert blocked['ember_pending_results']==1 and blocked['ember_oldest_result_seconds']>=10
    assert blocked['ember_delivery_failures_total'] and blocked['ember_matches']==1
    ws2, pending = await resume(guest.token)
    frozen(pending)
    await resume(guest.token, 'SESSION')
    await send(ws2, **action)
    frozen(await read(ws2))
    await send(ws2, op=p.ACT, seq=2, version=1, command=p.Command(kind=p.END))
    frozen(await read(ws2))
    local.unlink()
    local.with_suffix('.parked').rename(local)
    for ws in (ws1,ws2):
        frozen(await asyncio.wait_for(read(ws),6),False)
        await ws.close()
    durable = local/(match+'.json')
    stored = json.loads(durable.read_text(encoding='utf8'))
    assert stored['id']==match and stored['winner']==0 and stored['rosterVersion']==ROSTER_VERSION
    assert stored['content']==guest.content and folder.is_file()
    ws1, terminal = await resume(restored.token)
    frozen(terminal,False)
    await ws1.close()
    assert metrics()['ember_recovered_seats_total']==3 and metrics()['ember_matches']==0
    await asyncio.sleep(3.3)
    await resume(terminal.token, 'NO_ROOM')
    replay = directory/'replays'/(host.room+'-'+match+'.json')
    saved = json.loads(replay.read_text(encoding='utf8'))
    assert saved['matchId']==match and saved['content']==guest.content
    assert saved['rosterVersion']==ROSTER_VERSION and len(saved['steps'])==1
    # Restart with a damaged neighbour, no shared storage, and no Go process.
    (local/'broken.json').write_text('{',encoding='utf8')
    await restart_game()
    folder.unlink()
    folder.with_suffix('.parked').rename(folder)
    result = folder/durable.name
    await eventually(result.is_file, 'disk outbox was not redelivered after restart')
    assert result.read_bytes()==durable.read_bytes() and not list(folder.glob('*.tmp'))
    assert (local/'broken.bad').is_file()
    result.unlink()
    await eventually(result.is_file, 'unacknowledged delivery was dropped')
    shutil.copyfile(result, folder/'redelivery.json')
    await restart()
    login = call('/login', {'username':'playerone','password':'test-player-pass'})
    assert login['profile']['decks'][-1] == deck and login['profile']['owned'] == cards
    def history(token):
        return call('/me/matches', token=token)['items']
    await eventually(lambda: not durable.exists() and not list(folder.glob('*.json')),
                     'transactional receipt did not release local storage')
    win, = history(a)
    loss, = history(b)
    assert win['id'] == loss['id'] == match and win['outcome']=='win' and loss['outcome']=='loss'
    assert win['rosterVersion']==ROSTER_VERSION and win['content']==guest.content
    assert win['deck']=='远航' and win['opponent']=='PlayerTwo' and win['reason']=='concede'
    assert not history(third['token']) and not list(folder.glob('*.json'))
    await eventually(lambda: metrics()['ember_pending_results']==0, 'outbox count did not recover')
    # An independently restored conflicting delivery must remain available for
    # investigation without looping forever or replacing the committed result.
    conflict=json.dumps(dict(stored,winner=1),separators=(',',':')).encode()
    durable.write_bytes(conflict)
    await restart_game()
    rejected=durable.with_suffix('.rejected')
    await eventually(rejected.is_file,'conflict did not leave the retry queue')
    assert rejected.read_bytes()==conflict and not durable.exists()
    quarantined=folder.parent/'quarantine'/(result.name+'.'+hashlib.sha256(conflict).hexdigest())
    assert quarantined.read_bytes()==conflict
    await eventually(lambda: metrics()['ember_quarantined_results_total']==1, 'missing quarantine metric')
    assert metrics()['ember_pending_results']==0 and not result.exists()
    assert history(a)==[win] and history(b)==[loss]
    # Replay storage is secondary. Its failure must not lose an account result.
    archive = directory/'replays'
    archive.rename(directory/'replays.parked')
    archive.touch()
    bot, state = await enter(p.BOT, ticket(a, p.BOT))
    assert state.training
    for _ in range(600):
        if state.view.phase==p.VIEW_PHASE_OVER:
            break
        if state.view.legal:
            await asyncio.sleep(.025)
            await send(bot,op=p.ACT,seq=state.ack+1,version=state.view.version,command=state.view.legal[0])
        state = await read(bot)
    assert state.view.phase==p.VIEW_PHASE_OVER
    await bot.close()
    assert state.settlement==p.STORED and state.match_id!=match
    await eventually(lambda: len(history(a))==2, 'AI match was not imported')
    assert len(history(a))==2 and sum(not row['opponent'] for row in history(a))==1
    assert len(history(b))==1
    await eventually(lambda: metrics()['ember_archive_failures_total']==1, 'archive failure was invisible')
    await eventually(lambda: metrics()['ember_pending_results']==0, 'AI match not acknowledged')
    archive.unlink()
    (directory/'replays.parked').rename(archive)
    print('Accounts, concurrent tickets, 12s outage, pending and terminal recovery, restart, lost delivery, quarantine, archive failure and AI match passed.')


async def run(args):
    with tempfile.TemporaryDirectory() as td:
        directory = Path(td)
        for name in ('config','scripts'):
            shutil.copytree(ROOT/'content'/name, directory/name)
        game_port, player_port, metrics_port = port(), port(), port()
        url = f'ws://127.0.0.1:{game_port}'
        addr = f'127.0.0.1:{player_port}'
        api = 'http://'+addr
        client = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        def metrics():
            with client.open(f'http://127.0.0.1:{metrics_port}/metrics',timeout=3) as response:
                return {key:int(value) for line in response.read().decode().splitlines()
                        if line.startswith('ember_') for key,value in [line.split()]}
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

        def start_game():
            return start('server','--port',str(game_port),'--metrics',str(metrics_port),'--grace','3','--retain','3')

        async def restart_game():
            nonlocal game
            game.terminate()
            game.wait(timeout=10)
            game = start_game()
            for _ in range(160):
                if game.poll() is not None:
                    raise RuntimeError('game exited on restart')
                try:
                    ws = await open_socket(url)
                    await ws.close()
                    return
                except OSError:
                    await asyncio.sleep(.05)
            raise RuntimeError('game restart timeout')

        game = start_game()
        try:
            await restart()
            await exercise(url, call, stop, restart, restart_game, directory, metrics)
            if args.local:
                await smoke(url)
            if args.godot:
                env = dict(os.environ, APPDATA=td, XDG_DATA_HOME=td, EMBER_PLAYER_TEST='1',
                           EMBER_COLLECTION_SIZE=str(sum(c['limit'] for c in ROSTER['cards'])),
                           EMBER_STARTER_NAME=ROSTER['classes'][0]['preset'])
                if args.screens:
                    env['EMBER_SCREENSHOTS']=str(ROOT/'out')
                log = directory/'account-ui.log'
                flags = ['--headless'] if args.headless else []
                result = subprocess.run([args.godot,*flags,'--log-file',log,'--path',ROOT/'client','--resolution','1280x720',
                    '--script',ROOT/'tests/client/desktop.gd','--','--server='+url,'--player='+api],
                    env=env,timeout=48,creationflags=0x08000000 if os.name=='nt' else 0)
                report = log.read_text('utf-8')
                assert not result.returncode and 'PASS account' in report, report[-1250:]
                print('PASS account desktop, deck and history')
        finally:
            stop()
            game.terminate()
            game.wait(timeout=10)


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--bin',type=Path,default=ROOT/'out/win')
    parser.add_argument('--local',action='store_true')
    parser.add_argument('--godot')
    parser.add_argument('--headless',action='store_true')
    parser.add_argument('--screens',action='store_true')
    asyncio.run(run(parser.parse_args()))
