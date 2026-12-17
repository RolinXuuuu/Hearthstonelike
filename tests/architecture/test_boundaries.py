"""Fast source checks complement the standalone build and behavioral contracts."""
from pathlib import Path
import json
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT / 'server/game'
ENGINE = GAME / 'battle'
PURE_HEADERS = set("""
    algorithm array bit cassert cstddef cstdint functional limits map memory numeric
    optional ranges set span stdexcept string string_view tuple type_traits utility variant vector
""".split())
INCLUDE = re.compile(r'^\s*#\s*include\s*([<"])([^">]+)[">]')
IMPURE = re.compile(r'\b(?:thread_local|mutable|const_cast|random_device|system_clock|steady_clock)\b'
                    r'|\b(?:rand|srand|time|clock|getenv|fopen)\s*\(|\bstatic\s+(?!const\b|constexpr\b)')


# Catch straightforward namespace variables too. Constants and immutable lookup
# tables are allowed. Concurrent and replay tests cover the runtime behavior.
GLOBAL = re.compile(r'^(?!(?:const(?:expr)?|using|struct|enum|class|return|namespace)\b)'
                    r'(?:inline\s+|extern\s+)?[\w:]+(?:<[^()]+>)?\s+\w+\s*(?:=|;|\{)')


def violations(path, code):
    core = path.is_relative_to(ENGINE)
    for number, text in enumerate(code.splitlines(), 1):
        line = text.partition('//')[0]
        match = INCLUDE.match(line)
        if match:
            kind, name = match.groups()
            if name in PURE_HEADERS and kind == '<':
                continue
            base = GAME if name.startswith('battle/') else path.parent
            target = (base / name).resolve()
            if core and not (target.is_relative_to(ENGINE) and target.is_file()):
                yield f'{path}:{number} engine dependency: {name}'
            if not core and target.is_relative_to(ENGINE / 'core'):
                yield f'{path}:{number} private engine header: {name}'
        elif core and (IMPURE.search(line) or GLOBAL.match(line)):
            yield f'{path}:{number} state or external input: {line.strip()}'


class Architecture(unittest.TestCase):
    def test_engine_dependencies(self):
        errors = [e for path in GAME.rglob('*') if path.suffix in ('.cpp', '.hpp', '.inc')
                  for e in violations(path, path.read_text(encoding='utf-8'))]
        self.assertFalse(errors, '\n'.join(errors))

    def test_detect_reverse_edges(self):
        for code in ('#include "room/room.hpp"', '#include "../room/room.hpp"',
                     '#include <fstream>', '#include <boost/asio.hpp>', '#include "game.pb.h"',
                     'thread_local int state;', 'static int seed;', 'return std::rand();',
                     'State shared;', 'inline int cursor = 0;', 'std::vector<Action> queue{};'):
            with self.subTest(code=code):
                self.assertTrue(list(violations(ENGINE / 'engine.hpp', code)))
        self.assertTrue(list(violations(GAME / 'room/room.cpp', '#include "battle/core/commands.hpp"')))

    def test_no_card_literals_in_engine_or_scripts(self):
        catalogue = json.loads((ROOT/'client/cards.json').read_text(encoding='utf-8'))
        ids = {row['id'] for row in catalogue['cards']}
        errors = []
        for path in sorted([*ENGINE.rglob('*'), *(ROOT / 'content/scripts').rglob('*.lua')]):
            if path.suffix not in ('.cpp', '.hpp', '.inc', '.lua'):
                continue
            for number, line in enumerate(path.read_text(encoding='utf-8').splitlines(), 1):
                for token in re.findall(r'\b\d+\b', line):
                    if int(token) in ids:
                        errors.append(f'{path}:{number} card ID {token} belongs in content')
        self.assertFalse(errors, '\n'.join(errors))

    def test_native_dispatch_is_bound_to_the_declaring_script(self):
        core = ENGINE / 'core'
        declarations = json.loads((ROOT/'content/source/abilities.json').read_text(encoding='utf-8'))
        handlers = (core/'native.inc').read_text(encoding='utf-8')
        names = re.findall(r'^EMBER_NATIVE\((\w+), (\w+), (\w+)\)$', handlers, re.MULTILINE)
        keys = [(script, effect) for script, effect, _ in names]
        self.assertTrue(keys)
        self.assertEqual(keys, sorted(set(keys)))
        for script, effect, handler in names:
            with self.subTest(script=script, effect=effect):
                self.assertIn(effect, declarations[script])
                file = {'discover':'offers', 'chooseEffect':'decisions', 'resolveLegacy':'legacy',
                        'special':'special'}.get(handler, 'mechanics')
                code = (core/(file+'.cpp')).read_text(encoding='utf-8')
                self.assertRegex(code, rf'\bNative::{script}_{effect}\b')
                self.assertNotRegex(code, r'\be\s*[!=]=\s*"')
        for source in ('decisions', 'legacy', 'offers'):
            self.assertEqual(set(declarations[source]), {e for s, e in keys if s==source})
        self.assertNotIn('script=="native"', (core/'effects.cpp').read_text(encoding='utf-8'))

    def test_effects_and_history_do_not_reintroduce_per_card_state(self):
        model = (ENGINE/'model/player.hpp').read_text(encoding='utf-8')
        self.assertNotRegex(model, r'\b(?:wisdom|crusades|freeDemon|signature|captive|weakenUntil|'
                                   r'beastTurn|beastLast|undeadTurn|previousSpells|lastPlayed|soulbound)\b')
        for declaration in ('History<Play>', 'History<Id>', 'Modifiers<PlayerMod>', 'Modifiers<UnitMod>'):
            self.assertIn(declaration, model)

    def test_one_authority_for_card_prices(self):
        locations = (ENGINE/'core/queries.cpp', ENGINE/'core/pricing.cpp',
                     GAME/'projection/projection.cpp', GAME/'ai/search.cpp')
        for path in locations:
            with self.subTest(path=path):
                self.assertRegex(path.read_text(encoding='utf-8'), r'\bs\.price\(')
        for path in (locations[0], locations[2], ENGINE/'core/commands.cpp'):
            with self.subTest(path=path):
                self.assertNotRegex(path.read_text(encoding='utf-8'),
                                    r'\.paysLife\(|\.prices\.(?:spell|demon|weapon|combo|units)\b')
        self.assertNotIn('int cost(', (ENGINE/'model/player.hpp').read_text(encoding='utf-8'))

    def test_room_uses_immutable_inputs(self):
        room = (GAME / 'room/room.hpp').read_text(encoding='utf-8')
        self.assertIn('std::unique_ptr<const State>', room)
        self.assertIn('std::shared_ptr<const PublishedBundle>', room)
        self.assertIn('MatchGateway&', room)
        for path in (GAME / 'room').glob('*.*pp'):
            with self.subTest(path=path):
                self.assertNotRegex(path.read_text(encoding='utf-8'),
                                    r'\b(?:fstream|ofstream|ifstream|filesystem|const_cast)\b|exchange/(?:player_exchange|outbox)')
        for path in (GAME / 'battle/core').glob('*.cpp'):
            self.assertNotIn('battle/core/game.hpp', path.read_text(encoding='utf-8'))

    def test_data_center_uses_only_the_roster_and_repository(self):
        for path in (ROOT / 'server/player').rglob('*.go'):
            if path.name.endswith('_test.go'):
                continue
            with self.subTest(path=path):
                code = path.read_text(encoding='utf-8')
                self.assertNotRegex(code, r'\b(?:cards|rules|effects)\.json|content/scripts|game/battle')
                if path.name != 'bolt_store.go':
                    self.assertNotRegex(code, r'go\.etcd\.io/bbolt|\bbolt\.(?:DB|Tx|Bucket)\b')
                if path.name in {'auth.go', 'inventory.go', 'history.go'}:
                    self.assertNotIn('"os"', code)
        http = (ROOT / 'server/player/http.go').read_text(encoding='utf-8')
        self.assertNotIn('.drain(', http)

    def test_view_services_are_separate_from_input_and_rules(self):
        client = ROOT/'client'
        for path in (client/'Input').rglob('*.cs'):
            self.assertNotRegex(path.read_text(encoding='utf-8'),
                                r'\bEmber\.(?:UI|App|Storage|Network)\b|\bUiSkin\b')
        common = client/'UI/Common'
        for name in ('Skin', 'UiCanvas', 'CardFace', 'CardPress', 'CardInspection', 'HeroCameos'):
            with self.subTest(source=name):
                self.assertNotRegex((common/f'{name}.cs').read_text(encoding='utf-8'),
                                    r'\b(?:UiSkin|UiPages|UiDialogs|CardInspector|MatchController|PlayerApi)\b')
        self.assertNotIn('CardInspection', (common/'UiPages.cs').read_text(encoding='utf-8'))

    def test_client_dependency_direction(self):
        client = ROOT / 'client'
        for path in (client/'Presentation').rglob('*.cs'):
            with self.subTest(path=path):
                self.assertNotRegex(path.read_text(encoding='utf-8'),
                                    r'\b(?:Ember\.(?:UI|Network|Storage|Controls)|UiSkin|Button)\b')
        controller = (client/'App/MatchController.cs').read_text(encoding='utf-8')
        self.assertNotRegex(controller, r'\b(?:Godot|Ember\.UI|WebSocketPeer|HttpClient)\b')
        for module in ('Model','Precheck'):
            for path in (client/module).rglob('*.cs'):
                with self.subTest(path=path):
                    self.assertNotRegex(path.read_text(encoding='utf-8'),
                                        r'\b(?:Godot|Ember\.(?:UI|Presentation|Network|Controls|Storage))\b')

    def test_content_and_exchange_do_not_use_the_replay_service(self):
        for module in ("content", "exchange", "scripting", "support"):
            for path in (GAME/module).rglob("*"):
                if path.suffix not in (".cpp", ".hpp"):
                    continue
                with self.subTest(path=path):
                    self.assertNotRegex(path.read_text(encoding="utf-8"),
                                        r'#\s*include\s*[<"](?:app|replay|room|lobby|network|projection|ai)/')
        cmake = (ROOT/"server/CMakeLists.txt").read_text(encoding="utf-8")
        for target in ("game_content","player_exchange","digest"):
            line = next(line for line in cmake.splitlines() if line.startswith(f"target_link_libraries({target} "))
            self.assertNotRegex(line, r"\b(?:snapshots|replay|wire|room_service|planner)\b")

    def test_public_surface_and_packaging(self):
        api = (ENGINE / 'engine.hpp').read_text(encoding='utf-8')
        self.assertNotRegex(api, r'(?<!const )\b(?:State|Bundle)\s*&')
        adapter = (ENGINE / 'program.hpp').read_text(encoding='utf-8')
        self.assertNotRegex(adapter, r'(?<!const )\b(?:State|Bundle)\s*&')
        self.assertIn('!tests/battle/**', (ROOT / '.dockerignore').read_text().splitlines())
        self.assertNotIn('thread_local', (GAME / 'scripting/runtime.cpp').read_text(encoding='utf-8'))


if __name__ == '__main__':
    unittest.main()
