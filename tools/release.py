"""Bind package inputs to a completed build, including local source edits."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SERVICES = ('ember_server.exe', 'ember_player.exe', 'ember_sim.exe')
DATA = 'data_hearthstonelike_windows_x86_64'
CLIENT = ('hearthstonelike.exe', 'hearthstonelike.pck')
SOURCES = ('server', 'protocol', 'client', 'art/Cards', 'content/source/*.json',
           'content/config/*.json', 'content/scripts', 'tools/simulator.cpp',
           'tools/export.py', 'tools/roster.py', 'tools/build.ps1', 'tools/bootstrap.ps1',
           'tools/package.ps1', 'tools/release.py', 'deploy/Play.cmd', 'deploy/Showcase.cmd')


def run(*cmd):
    return subprocess.check_output(cmd, cwd=ROOT).decode('utf-8').strip()


def sha(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def hashes(root, names):
    return {name: sha(root/name) for name in sorted(names)}


def source():
    # Include untracked inputs in a development checkout. Never hash ignored build caches.
    names = run('git', 'ls-files', '-z', '--cached', '--others', '--exclude-standard',
                '--', *SOURCES).rstrip('\0').split('\0')
    inputs = hashes(ROOT, [name for name in names if (ROOT/name).is_file()])
    if not inputs:
        raise ValueError('missing source files')
    fingerprint = hashlib.sha256(json.dumps(inputs, sort_keys=True, separators=(',', ':')).encode()).hexdigest()
    return {'source': fingerprint, 'revision': run('git','rev-parse','HEAD'), 'sourceFiles': len(inputs)}


def read(path):
    return json.loads(path.read_text(encoding='utf8'))


def write(path, data):
    with tempfile.TemporaryDirectory(dir=path.parent) as folder:
        pending = Path(folder)/path.name
        pending.write_text(json.dumps(data, ensure_ascii=False, sort_keys=True, indent=2)+'\n',
                           encoding='utf8', newline='\n')
        pending.replace(path)


def compare(expected, actual, label):
    if expected != actual:
        changed = sorted(key for key in set(expected) | set(actual) if expected.get(key)!=actual.get(key))
        raise ValueError(f"{label} differs from the recorded build: {', '.join(changed[:8])}")


def runtime(root):
    base = root/'config'
    inputs = list(base.glob('*.json')) + [p for p in (root/'scripts').rglob('*') if p.is_file()]
    return hashes(root, [p.relative_to(root).as_posix() for p in inputs])


def desktop(root):
    if not (root/DATA/'hearthstonelike.dll').is_file():
        raise ValueError('missing exported desktop assembly')
    files = [p.relative_to(root).as_posix() for p in (root/DATA).rglob('*') if p.is_file()]
    return hashes(root, [*CLIENT, *files])


def public_versions():
    data = read(ROOT/'client/cards.json')
    protocol = (ROOT/'protocol/game.proto').read_text(encoding='utf8')
    version = re.search(r'\bPROTOCOL_VERSION_CURRENT\s*=\s*(\d+)', protocol)
    if not version:
        raise ValueError('missing protocol version')
    return {'protocol':int(version[1]), 'rosterVersion':data['rosterVersion'],
            'catalogueVersion':data['catalogueVersion']}


def build_stamp(binary, identity):
    # Read the executable's own version declarations via an isolated, real record.
    with tempfile.TemporaryDirectory() as folder:
        file = Path(folder)/'probe.json'
        run(binary/'ember_sim.exe','record',file,'465')
        probe = read(file)
    versions = public_versions()
    for key in ('protocol', 'rosterVersion'):
        if versions[key] != probe[key]:
            raise ValueError(f'simulator and catalogue disagree on {key}')
    versions.update({key:probe[key] for key in ('engine','snapshot','content')})
    return {**identity, 'versions':versions, 'services':hashes(binary, SERVICES),
            'runtime':runtime(ROOT/'content'),
            'tools':{'python':sys.version.split()[0], 'go':run('go','version'),
                     'cmake':run('cmake','--version').splitlines()[0]}}


def verify_build(stamp, binary, identity):
    compare({key:stamp[key] for key in identity}, identity, 'source')
    compare(stamp['services'], hashes(binary, SERVICES), 'executables')
    compare(stamp['runtime'], runtime(ROOT/'content'), 'content')
    versions = public_versions()
    compare({key:stamp['versions'][key] for key in versions}, versions, 'client contract')


def main():
    cli = argparse.ArgumentParser()
    cli.add_argument('action', choices=('identity','build','check','export','package'))
    cli.add_argument('--bin', type=Path, default=ROOT/'out/win')
    cli.add_argument('--game', type=Path, default=ROOT/'out/game')
    cli.add_argument('--expect')
    cli.add_argument('--dest', type=Path)
    cli.add_argument('--online', action='store_true')
    args = cli.parse_args()
    identity = source()
    if args.action == 'identity':
        print(identity['source'])
        return
    if args.action in ('build','export','package') and args.expect != identity['source']:
        raise ValueError('source changed during build or export')
    if args.online and args.action not in ('check','package'):
        cli.error('online is only supported for client verification')
    binary = args.bin.resolve()
    file = binary/'build-stamp.json'
    if args.action == 'build':
        write(file, build_stamp(binary, identity))
        return
    if args.online:
        stamp = {**identity, 'versions':public_versions()}
    else:
        stamp = read(file)
        verify_build(stamp, binary, identity)
    exported = args.game/'desktop-stamp.json'
    if args.action == 'export':
        write(exported, {**identity, 'client':desktop(args.game)})
    if args.action == 'package':
        if not args.dest:
            cli.error('package requires --dest')
        if args.online:
            stamp['client'] = hashes(args.dest, ['Emberfall.exe'])
        else:
            compare(stamp['services'], hashes(args.dest, SERVICES), 'packaged services')
            compare(stamp['runtime'], runtime(args.dest), 'packaged rules')
            client = read(exported)
            compare(client, {**identity, 'client':desktop(args.dest)}, 'desktop export')
            stamp['client'] = client['client']
        stamp['mode'] = 'online' if args.online else 'local'
        write(args.dest/'release.json', stamp)
    print('Verified', identity['source'], stamp['versions'])


if __name__ == '__main__':
    main()
