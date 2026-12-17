"""A behavioral trace must identify the first drift even across snapshot revisions."""
import io
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'integration'))
from rules import compare_traces

BASE = """seed step seat command cursor events seat0 seat1 state
17 1 0 keep 80 draw first second s1
17 2 1 play 81 hit a b s2
17 3 0 attack 82 death c d s3
"""


class Trace(unittest.TestCase):
    def test_first_difference_names_seed_step_and_field(self):
        for token, field in [('play','command'), ('81','cursor'), ('hit','events'), ('a','seat0'), ('b','seat1')]:
            with self.subTest(field=field):
                other = BASE.replace(f' {token} ', ' wrong ').replace(' death ', ' wrong ')
                with self.assertRaisesRegex(AssertionError, f'seed=17 step=2 {field}'):
                    compare_traces(io.StringIO(BASE), io.StringIO(other), same_snapshot=False)

    def test_snapshot_compatibility_is_an_explicit_choice(self):
        other = BASE.replace('s1', 'new')
        with self.assertRaisesRegex(AssertionError, 'step=1 state'):
            compare_traces(io.StringIO(BASE), io.StringIO(other))
        self.assertEqual(compare_traces(io.StringIO(BASE), io.StringIO(other), same_snapshot=False), ({17}, 3))
        with self.assertRaisesRegex(AssertionError, 'truncated'):
            compare_traces(io.StringIO(BASE), io.StringIO(BASE.rsplit('\n', 2)[0]))

