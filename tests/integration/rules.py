"""Verify actual cards, ordered matchups and restorations without retaining logs."""
import argparse
import itertools
import json
import os
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[2]
TRACE_COLUMNS = 'seed step seat command cursor events seat0 seat1 state'.split()


def compare_traces(left, right, *, same_snapshot=True):
    """Compare line by line so the first differing seed, step and field survive."""
    for stream in (left, right):
        if next(stream, '').split() != TRACE_COLUMNS:
            raise AssertionError('missing trace header')
    steps = 0
    seeds = set()
    columns = TRACE_COLUMNS if same_snapshot else TRACE_COLUMNS[:-1]
    for a, b in itertools.zip_longest(left, right, fillvalue=''):
        x, y = a.split(), b.split()
        if len(x) != len(TRACE_COLUMNS) or len(y) != len(TRACE_COLUMNS):
            raise AssertionError(f'truncated trace after {steps} steps')
        for index, name in enumerate(columns):
            if x[index] != y[index]:
                raise AssertionError(f'seed={x[0]} step={x[1]} {name}: {x[index]} != {y[index]}')
        seeds.add(int(x[0]))
        steps += 1
    if not steps:
        raise AssertionError('empty trace')
    return seeds, steps


def verify_traces(binary, games):
    def capture():
        out = subprocess.run([str(binary), 'trace', str(games), '1'], cwd=ROOT, check=True,
                             stdout=subprocess.PIPE, text=True)
        return iter(out.stdout.splitlines())

    seeds, steps = compare_traces(capture(), capture())
    if seeds != set(range(1, games + 1)):
        raise AssertionError('incomplete trace corpus')
    print(f'Matched {games} traces twice across {steps} steps, including both private views.')


def verify(binary, full):
    roster = json.loads((ROOT/'content/config/roster.json').read_text(encoding='utf-8'))
    expected = {row['id'] for row in roster['cards']}
    heroes = {row['id'] for row in roster['classes']}
    pairs = set(itertools.product(heroes, repeat=2))
    verify_traces(binary, len(pairs))
    jobs = [('draft', 100000, 8), ('audit', 1210, 3), ('draft-ai', 121, 3)] if full else [
        ('fuzz', 10000, 2), ('draft', 2000, 2)]
    games = steps = restores = 0
    for mode, count, workers in jobs:
        cmd = [str(binary), mode, str(count), str(workers), '1']
        print('Running', *cmd, flush=True)
        proc = subprocess.run(cmd, cwd=ROOT, text=True, capture_output=True)
        if proc.returncode:
            raise RuntimeError(f"{mode} failed ({proc.returncode})\n{proc.stdout[-500:]}\n{proc.stderr}")
        lines = proc.stdout.splitlines()
        print(lines[-1], flush=True)
        if not lines[-1].startswith(f'{mode}={count} first=1 '):
            raise AssertionError('incomplete run')
        if mode == 'fuzz':
            continue
        totals = dict(re.findall(r'([a-z_]+)=(\d+)', lines[-2]))
        print(lines[-2], flush=True)
        n = count * (2 if mode=='draft-ai' else 1)
        actual = {(int(a), int(b)):int(k) for a,b,k in re.findall(
            r'^left=(\d+) right=(\d+) games=(\d+)$', proc.stdout, re.MULTILINE)}
        if set(actual)!=pairs or sum(actual.values())!=n or int(totals['verified_games'])!=n:
            raise AssertionError(f'{mode} missing ordered pairs {pairs-set(actual)}')
        if full and mode=='draft':
            played = {int(i) for i in re.findall(r'^card=(\d+) played=1$', proc.stdout, re.MULTILINE)}
            if played!=expected or len(played)!=int(totals['cards_played']):
                raise AssertionError(f'missing {expected-played}, unexpected {played-expected}')
            print(f'Covered all {len(played)} collectible IDs')
        if int(totals['restored'])<n or int(totals['verified_steps'])<n:
            raise AssertionError(f'{mode} missing state checks')
        games += n
        steps += int(totals['verified_steps'])
        restores += int(totals['restored'])
    print(f'Passed {games} replays, {steps} steps and {restores} snapshot restores.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--bin', type=Path, default=ROOT/'out/win')
    parser.add_argument('--full', action='store_true')
    parser.add_argument('--compare', nargs=2, type=Path, metavar=('BEFORE', 'AFTER'),
                        help='compare two ember_sim trace files instead of running simulations')
    parser.add_argument('--changed-snapshot', action='store_true',
                        help='omit only the state digest when comparing different snapshot schemas')
    args = parser.parse_args()
    if args.compare:
        with args.compare[0].open(encoding='utf-8-sig') as before, args.compare[1].open(encoding='utf-8-sig') as after:
            seeds, steps = compare_traces(before, after, same_snapshot=not args.changed_snapshot)
        print(f'Matched {len(seeds)} traces across {steps} steps. State digest included: {not args.changed_snapshot}')
    elif args.changed_snapshot:
        parser.error('--changed-snapshot requires --compare')
    else:
        verify(args.bin.resolve()/('ember_sim.exe' if os.name=='nt' else 'ember_sim'), args.full)
