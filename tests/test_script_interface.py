import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from script_interface import find_calls  # noqa: E402


class FindCallsTest(unittest.TestCase):
    def test_counts_arguments_and_detects_use(self):
        text = 'ADD_A()\n  ADD_B(1, f(2, 3), "x,)")\nlocal v = ADD_A({1, 2})\nother.ADD_A(1)\n'
        self.assertEqual(list(find_calls(text, {"ADD_A", "ADD_B"})),
                         [("ADD_A", 0, False), ("ADD_B", 3, False), ("ADD_A", 1, True)])


if __name__ == "__main__":
    unittest.main()
