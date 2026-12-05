import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from lua_bindings import GLOBALS_INDEX, PUSHCCLOSURE, PUSHSTRING, SETTABLE, find_bindings  # noqa: E402


class FindBindingsTest(unittest.TestCase):
    def test_matches_only_global_registration(self):
        def triple(name, function, index):
            return [(1, 0, PUSHSTRING, {5: name}), (1, 0, PUSHCCLOSURE, {5: function, 6: 0}),
                    (1, 0, SETTABLE, {5: index})]

        sequence = triple(10, 20, GLOBALS_INDEX) + triple(11, 21, 3)
        self.assertEqual(list(find_bindings(sequence)), [(10, 20, 0, 1)])


if __name__ == "__main__":
    unittest.main()
