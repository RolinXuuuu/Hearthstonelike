"""Build desktop fixture replies against the same exported public data as the game."""
import hashlib
import json
from pathlib import Path

import game_pb2 as p

CATALOGUE = json.loads((Path(__file__).resolve().parents[2]/'client/cards.json').read_text('utf-8'))
CARDS = {row['id']: row for row in CATALOGUE['cards']}
FACES = [p.Face(**{key:row[key] for key in ('id','name','kind','text','cost','attack','health','faction','art')})
         for row in CARDS.values()]


def check_opening(req):
    assert req.protocol == p.PROTOCOL_VERSION_CURRENT and not req.account
    assert req.roster_version == CATALOGUE['rosterVersion']
    assert req.catalogue_version == CATALOGUE['catalogueVersion']
    assert req.op == p.BOT and len(req.deck) == 30


def reply(*, room='581097', token='', **fields):
    if fields.get('error') and 'view' not in fields:
        return p.Reply(**fields)
    return p.Reply(room=room, match_id=hashlib.sha256(room.encode()).hexdigest(),
                   token=token, faces=FACES if token else [], content=hashlib.sha256(b'fixture').hexdigest(),
                   catalogue_version=CATALOGUE['catalogueVersion'], roster_version=CATALOGUE['rosterVersion'],
                   **fields)
