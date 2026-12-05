import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from mips_calls import calls  # noqa: E402


class CallsTest(unittest.TestCase):
    def test_resolves_arguments_including_delay_slot(self):
        words = [
            0x27BDFFE0,  # addiu sp, sp, -0x20
            0x3C050030,  # lui a1, 0x30
            0x3C060030,  # lui a2, 0x30
            0x24C67DF0,  # addiu a2, a2, 0x7df0
            0x0C000040,  # jal 0x100
            0x24A5FFF0,  # addiu a1, a1, -0x10 (delay slot)
            0x0C000040,  # jal 0x100
            0x00000000,  # nop
        ]
        first, second = list(calls(words, 0x1000, 0))
        self.assertEqual(first[:3], (0x1000, 0x1010, 0x100))
        self.assertEqual((first[3][5], first[3][6]), (0x2FFFF0, 0x307DF0))
        # Gli argomenti non sopravvivono alla chiamata precedente.
        self.assertNotIn(5, second[3])

    def test_load_invalidates_register(self):
        words = [0x3C040030, 0x8C840000, 0x0C000040, 0]  # lui a0; lw a0, 0(a0); jal; nop
        self.assertNotIn(4, next(calls(words, 0, 0))[3])


if __name__ == "__main__":
    unittest.main()
