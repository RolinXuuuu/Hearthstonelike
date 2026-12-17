"""Use a generated client stub. Run protoc --python_out=out -Iprotocol game.proto first."""
import argparse
import asyncio
import json
import hashlib
import math
import random
import sys
import time
from pathlib import Path
from websockets.asyncio.client import connect

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'out'))
import game_pb2 as p

ROSTER = json.loads((ROOT / 'content/config/roster.json').read_text(encoding='utf8'))
ROSTER_VERSION = hashlib.sha256((ROOT/'content/config/roster.json').read_text(encoding='utf-8').encode()).hexdigest()
CATALOGUE_VERSION = json.loads((ROOT/'client/cards.json').read_text(encoding='utf-8'))['catalogueVersion']
PRESETS = {c['id']: c['deck'] for c in ROSTER['classes']}

async def open_socket(url):
    return await connect(url, proxy=None, compression=None, open_timeout=20, close_timeout=2)

async def send(ws, **kw):
    kw.setdefault('protocol',p.PROTOCOL_VERSION_CURRENT)
    kw.setdefault('roster_version',ROSTER_VERSION)
    kw.setdefault('catalogue_version',CATALOGUE_VERSION)
    await ws.send(p.Request(**kw).SerializeToString())

async def read(ws, error=''):
    r = p.Reply.FromString(await asyncio.wait_for(ws.recv(), 45))
    assert r.error == error, (r.error, error)
    if not r.error:
        assert r.roster_version == ROSTER_VERSION and r.catalogue_version == CATALOGUE_VERSION
    if r.HasField('view'):
        own, foe = r.view.side, 1-r.view.side
        assert not r.view.players[foe].hand and not r.view.players[foe].secrets
        assert len(r.view.players[own].secrets) == r.view.players[own].secret_count
        assert len(r.view.players[own].hand) == r.view.players[own].hand_count
        slots = r.view.players[own].hand
        assert len({h.instance for h in slots}) == len(slots)
        assert all(h.instance > 0 and h.card > 0 and h.cost >= 0 for h in slots)
        for cmd in r.view.legal:
            if cmd.kind == p.PLAY:
                assert slots[cmd.source].instance == cmd.instance
                assert 0 <= cmd.position <= len(r.view.players[own].board)
    return r

async def join(ws, op, faction=1, room=''):
    await send(ws, op=op, room=room, faction=faction, deck=PRESETS[faction])
    return await read(ws)

async def expect_denied(url, error, **request):
    ws = await open_socket(url)
    try:
        await send(ws, **request)
        reply = await read(ws, error)
        assert not reply.token and not reply.HasField('view')
    finally:
        await ws.close()

async def smoke(url):
    bad=await open_socket(url)
    await send(bad,op=p.CREATE,deck=[10001]*30,faction=1)
    await read(bad,'DECK')
    await bad.close()
    a,b=await open_socket(url),await open_socket(url)
    host=await join(a,p.CREATE)
    assert len(host.room)==6 and host.room.isascii() and host.room.isdigit()
    await expect_denied(url,'PROTOCOL',op=p.JOIN,room=host.room,protocol=1)
    await expect_denied(url,'ROSTER_MISMATCH',op=p.JOIN,room=host.room,roster_version='old',faction=1,deck=PRESETS[1])
    await expect_denied(url,'DECK',op=p.JOIN,room=host.room,faction=1,deck=[10001]*30)
    await join(b,p.JOIN,2,host.room)
    first=await read(a)
    assert first.view.version==0
    await expect_denied(url,'ROOM_BUSY',op=p.JOIN,room=host.room,faction=1,deck=PRESETS[1])
    await send(a,op=p.ACT,seq=1,command=p.Command(kind=p.PLAY))
    await read(a,'ILLEGAL')
    req=dict(op=p.ACT,seq=1,command=p.Command(kind=p.KEEP))
    await send(a,**req)
    after=await read(a)
    await read(b)
    await send(a,**req)
    assert (await read(a)).view.version==after.view.version==1
    await send(b,**req)
    await read(b,'STALE')
    await a.close()
    assert not (await read(b)).view.players[0].connected
    a=await open_socket(url)
    await send(a,op=p.RESUME,room=host.room,token=host.token)
    restored=await read(a)
    assert restored.view.version==1 and restored.ack==1 and restored.token!=host.token
    await read(b)
    await expect_denied(url,'SESSION',op=p.RESUME,room=host.room,token=host.token)
    await send(b,version=1,**req)
    states=[await read(a),await read(b)]
    assert states[0].view.turn==1
    for _ in range(600):
        v=states[0].view
        if v.phase==p.VIEW_PHASE_OVER:break
        side=v.actor
        r=states[side]
        # Keep automated play below the socket's 50 requests/s limit even on loopback.
        await asyncio.sleep(.025)
        await send((a,b)[side],op=p.ACT,seq=r.ack+1,version=v.version,command=r.view.legal[0])
        states=[await read(a),await read(b)]
        assert states[0].view.version==states[1].view.version==v.version+1
    assert states[0].view.phase==p.VIEW_PHASE_OVER
    print('pvp steps',states[0].view.version,'winner',states[0].view.winner)
    await a.close()
    await b.close()
    await expect_denied(url,'NO_ROOM',op=p.RESUME,room=host.room,token=restored.token)
    a=await open_socket(url)
    r=await join(a,p.BOT)
    for _ in range(600):
        if r.view.phase==p.VIEW_PHASE_OVER:break
        if r.view.legal:
            await asyncio.sleep(.025)
            await send(a,op=p.ACT,seq=r.ack+1,version=r.view.version,command=r.view.legal[0])
        r=await read(a)
    assert r.view.phase==p.VIEW_PHASE_OVER
    print('bot steps',r.view.version,'winner',r.view.winner)
    await a.close()

async def run_load(args):
    sem=asyncio.Semaphore(20)
    ready=asyncio.Event()
    # Bound measurement memory even during a 24-hour, 40M+ request soak.
    lat=[0]*45001
    started=0
    end=0
    async def worker(i):
        nonlocal started
        rng=random.Random(i)
        bot=i<args.rooms*args.bot_fraction
        while True:
            async with sem:
                a=await open_socket(args.url)
                sockets=[a]
                r=await join(a,p.BOT if bot else p.CREATE)
                states=[r]
                if not bot:
                    b=await open_socket(args.url)
                    sockets.append(b)
                    states.append(await join(b,p.JOIN,2,r.room))
                    states[0]=await read(a)
            if not ready.is_set():
                started+=1
                await ready.wait()
                await asyncio.sleep(rng.uniform(0,args.interval))
            while time.monotonic()<end and states[0].view.phase!=p.VIEW_PHASE_OVER:
                side=states[0].view.actor
                if bot and side==1:
                    states[0]=await read(a)
                    continue
                me=states[side]
                if not me.view.legal: raise RuntimeError('empty legal set')
                t=time.monotonic()
                await send(sockets[side],op=p.ACT,seq=me.ack+1,version=me.view.version,command=me.view.legal[0])
                states=[await read(ws) for ws in sockets]
                lat[min(45000,math.ceil((time.monotonic()-t)*1000))]+=1
                await asyncio.sleep(max(0,t+args.interval-time.monotonic()))
            for ws in sockets: await ws.close()
            if time.monotonic()>=end:return
    async with asyncio.TaskGroup() as group:
        for i in range(args.rooms):group.create_task(worker(i))
        while started<args.rooms:await asyncio.sleep(.05)
        end=time.monotonic()+args.seconds
        ready.set()
        print('ready',started,flush=True)
    count=sum(lat)
    if not count: raise RuntimeError('no commands completed')
    total=0
    for p99,n in enumerate(lat):
        total+=n
        if total*100>=count*99: break
    print(json.dumps(dict(rooms=args.rooms,bot_fraction=args.bot_fraction,seconds=args.seconds,
        commands=count,rate=count/args.seconds,round_trip_p99_ms=p99)),flush=True)
    return p99

if __name__=='__main__':
    cli=argparse.ArgumentParser()
    cli.add_argument('--url',default='ws://127.0.0.1:9071')
    cli.add_argument('--rooms',type=int,default=0)
    cli.add_argument('--bot-fraction',type=float,default=0)
    cli.add_argument('--seconds',type=int,default=120)
    cli.add_argument('--interval',type=float,default=2)
    args=cli.parse_args()
    if not (0<=args.bot_fraction<=1 and args.rooms>=0 and args.seconds>0 and args.interval>0):
        cli.error('invalid load profile')
    asyncio.run(run_load(args) if args.rooms else smoke(args.url))
