"""Compile the designer workbook with Luban and emit the public catalogue."""
import json
import os
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
os.chdir(root)
subprocess.run([os.getenv('DOTNET', 'dotnet'), os.getenv('LUBAN', '.tools/luban/Luban/Luban.dll'),
                '--conf', 'content/config/luban.conf', '-t', 'game', '-d', 'json', '--strict',
                '-x', 'outputDataDir=out/tables'], check=True)
cards = json.loads(Path('out/tables/cards.json').read_text(encoding='utf-8-sig'))
settings = json.loads(Path('content/config/rules.json').read_text(encoding='utf-8'))
public = ['id', 'name', 'faction', 'kind', 'cost', 'attack', 'health', 'text', 'art']
for path, data in [('content/config/cards.json', cards), ('client/cards.json', {
        'cards': [{k: c[k] for k in public} for c in cards+settings['extras']],
        'presets': settings['presets']})]:
    Path(path).parent.mkdir(exist_ok=True)
    Path(path).write_text(json.dumps(data, ensure_ascii=False, indent=2)+'\n',encoding='utf-8', newline='\n')
