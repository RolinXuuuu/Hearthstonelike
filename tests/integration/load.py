"""Isolated loopback load and server-side counters for the R8 acceptance run."""
import argparse
import asyncio
import os
from pathlib import Path
import shutil
import statistics
import subprocess
import tempfile
import urllib.request

from network import ROOT, open_socket, run_load
from player import port


async def sample(args):
    metrics = port()
    game = port()
    binary = args.bin.resolve()/('ember_server.exe' if os.name=='nt' else 'ember_server')
    with tempfile.TemporaryDirectory(prefix='ember-load-') as work:
        for part in ('scripts', 'config'):
            shutil.copytree(ROOT/'content'/part, Path(work)/part)
        service = subprocess.Popen([binary,'--port',str(game),'--metrics',str(metrics),
                                    '--threads','4','--ai','2'],cwd=work)
        try:
            args.url = f'ws://127.0.0.1:{game}'
            for _ in range(160):
                if service.poll() is not None:
                    raise RuntimeError('test service exited')
                try:
                    ws = await open_socket(args.url)
                    await ws.close()
                    break
                except OSError:
                    await asyncio.sleep(.05)
            else:
                raise RuntimeError('startup timeout')
            p99 = await run_load(args)
            client = urllib.request.build_opener(urllib.request.ProxyHandler({}))
            with client.open(f'http://127.0.0.1:{metrics}/metrics',timeout=4) as response:
                stats = {k:int(v) for line in response.read().decode().splitlines()
                         if line.startswith('ember_') for k,v in [line.split()]}
            print('actions',stats['ember_actions_total'],'faults',stats['ember_match_faults_total'],
                  'rejections',stats['ember_rejected_total'],flush=True)
            if not stats['ember_actions_total'] or stats['ember_match_faults_total'] or stats['ember_rejected_total']:
                raise RuntimeError(stats)
            return p99
        finally:
            service.terminate()
            service.wait(timeout=10)


if __name__=='__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--bin',type=Path,default=ROOT/'out/win')
    parser.add_argument('--rounds',type=int,default=3)
    parser.add_argument('--seconds',type=int,default=120)
    parser.set_defaults(rooms=20,bot_fraction=.25,interval=2)
    args = parser.parse_args()
    if min(args.rounds,args.seconds)<1:
        parser.error('positive rounds and seconds required')
    samples = [asyncio.run(sample(args)) for _ in range(args.rounds)]
    print('P99 samples (ms)',samples,'median',statistics.median(samples))
