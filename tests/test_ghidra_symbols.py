import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from ghidra_symbols import class_name, symbols  # noqa: E402


def record(name, base, methods):
    return {"name": name, "base": base, "typeinfo_functions": [],
            "vtables": [{"address": 0x1000 + len(name), "methods": methods}]}


class SymbolsTest(unittest.TestCase):
    def test_class_name(self):
        self.assertEqual(class_name("5cHero"), "cHero")
        self.assertEqual(class_name("Q24_STL11range_error"), "Q24_STL11range_error")

    def test_inherited_method_belongs_to_base_and_unrelated_use_is_shared(self):
        classes = {
            1: record("1A", None, [0x10, 0x20]),
            2: record("2Bb", 1, [0x10, 0x30]),
            3: record("3Ccc", None, [0x20]),
        }
        rows = {row[1]: row for row in symbols(classes) if row[0] != "label"}
        self.assertEqual(rows[0x10][2:4], ("A", "vf01"))
        self.assertEqual(rows[0x30][2:4], ("Bb", "vf02"))
        self.assertEqual(rows[0x20][0], "comment")


if __name__ == "__main__":
    unittest.main()
